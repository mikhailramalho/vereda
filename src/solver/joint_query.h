// Stage solver: an optional counterexample search beside an individual query.
#pragma once
#include <llvm/Support/raw_ostream.h>
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <sys/prctl.h>
#include <sys/eventfd.h>
#include <sys/wait.h>
#include <unistd.h>

namespace vereda::solver {

// The parent keeps the live incremental solver. A child may offer a SAT
// model from a copy of the same scope. The child waits twice: first for
// the parent's solver to be inside a query, then for permission to print
// the trace and write the witness. Neither solver ever uses the other's
// terms or model handles.
class JointQuery {
  pid_t child = -1;
  int permission = -1, result = -1;
  bool started = false;
  bool ready = false;

  static bool send(int fd, eventfd_t value = 1) {
    int r;
    do {
      r = eventfd_write(fd, value);
    } while (r < 0 && errno == EINTR);
    return r == 0;
  }

  static bool receive(int fd, eventfd_t &value) {
    int r;
    do {
      r = eventfd_read(fd, &value);
    } while (r < 0 && errno == EINTR);
    return r == 0;
  }

  void awaitPermission() const {
    eventfd_t value;
    if (!receive(permission, value))
      std::_Exit(0);
  }

  bool reap() {
    int status;
    pid_t r;
    do {
      r = waitpid(child, &status, 0);
    } while (r < 0 && errno == EINTR);
    child = -1;
    return r > 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0;
  }

public:
  static inline thread_local JointQuery *active = nullptr;
  JointQuery() = default;
  JointQuery(const JointQuery &) = delete;
  ~JointQuery() {
    if (active == this)
      active = nullptr;
    if (child > 0) {
      kill(child, SIGKILL);
      reap();
    }
    if (permission >= 0)
      close(permission);
    if (result >= 0)
      close(result);
  }

  // Resource failures leave the ordinary individual solver in charge.
  bool start() {
    permission = eventfd(0, EFD_CLOEXEC);
    result = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    if (permission < 0 || result < 0)
      return false;
    pid_t parent = getpid();
    llvm::outs().flush();
    llvm::errs().flush();
    child = fork();
    if (child < 0)
      return false;
    if (child > 0) {
      active = this;
      return false;
    }
    if (prctl(PR_SET_PDEATHSIG, SIGKILL) || getppid() != parent)
      std::_Exit(0);
    awaitPermission();
    return true;
  }

  // Called by Bitwuzla during its normal termination polling. No elapsed
  // time or work counter is involved. Only a real SAT offer can stop it.
  bool poll() {
    if (!started) {
      started = true;
      send(permission);
    }
    eventfd_t value;
    if (!ready)
      ready = receive(result, value);
    return ready;
  }

  void offer() const {
    if (!send(result))
      std::_Exit(0);
    awaitPermission();
  }

  [[noreturn]] void finish(size_t idx) const {
    std::_Exit(send(result, idx + 1) ? 0 : 1);
  }

  bool interrupted() const { return ready && active == this; }

  bool accept(size_t &idx) {
    // Consume the offer even if the child fails. A retry and any later
    // assumptions must run without this child's termination callback.
    active = nullptr;
    eventfd_t value;
    if (!send(permission) || !reap() || !receive(result, value))
      return false;
    idx = value - 1;
    return true;
  }
};
} // namespace vereda::solver
