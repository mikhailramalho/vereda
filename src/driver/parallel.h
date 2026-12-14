// Stage driver: pass completed base bounds to the induction process.
#pragma once
#include <cerrno>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fcntl.h>
#include <mutex>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace vereda::driver {
class Parallel {
  // The reader drains the socket even while the step solver is blocked.
  // A full pipe must never keep the base from reaching a counterexample.
  std::mutex mutex;
  std::condition_variable ready;
  std::deque<std::vector<char>> pending;
  std::thread reader;
  pid_t child = -1;
  int fd = -1;
  bool stopping = false, won = false, exhausted = false;
  size_t width = 0;

  bool transfer(char *p, size_t n, bool send) {
    while (n) {
      ssize_t r = send ? ::write(fd, p, n) : ::read(fd, p, n);
      if (r < 0 && errno == EINTR)
        continue;
      if (r <= 0)
        return false;
      p += r;
      n -= r;
    }
    return true;
  }

  void drain() {
    char tag;
    while (transfer(&tag, 1, false)) {
      if (tag == 'B') {
        std::vector<char> data(width);
        if (!transfer(data.data(), width, false))
          break;
        std::lock_guard lock(mutex);
        pending.push_back(std::move(data));
        ready.notify_one();
        continue;
      }
      std::unique_lock lock(mutex);
      if (stopping)
        return;
      if (tag == 'E') {
        exhausted = true;
        // Queue UNKNOWN behind every bound still eligible for a proof.
        pending.emplace_back();
        ready.notify_one();
        return;
      }
      won = true;
      lock.unlock();
      forwardResult();
    }
    std::lock_guard lock(mutex);
    if (!stopping) {
      pending.emplace_back();
      ready.notify_one();
    }
  }

  // The step can still be inside solve(). Silence its progress output
  // before granting the base exclusive access to stdout and the witness.
  [[noreturn]] void forwardResult() {
    int output = dup(STDOUT_FILENO);
    int sink = open("/dev/null", O_WRONLY);
    if (output < 0 || sink < 0 || dup2(sink, STDOUT_FILENO) < 0)
      std::_Exit(6);
    char ack = 'A';
    transfer(&ack, 1, true);
    int status = 0;
    rusage base{}, step{};
    pid_t result;
    do {
      result = wait4(child, &status, 0, &base);
    } while (result < 0 && errno == EINTR);
    getrusage(RUSAGE_SELF, &step);
    dprintf(output, "[INFO] Peak memory: %ld MB\n",
            (base.ru_maxrss + step.ru_maxrss) / 1024);
    std::_Exit(result > 0 && WIFEXITED(status) ? WEXITSTATUS(status) : 6);
  }

public:
  bool base() const { return child == 0; }
  bool step() const { return child > 0; }
  long peak = 0;

  bool start(size_t bytes) {
    width = bytes;
    int ends[2];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, ends))
      return false;
    pid_t parent = getpid();
    child = fork();
    if (child < 0) {
      close(ends[0]);
      close(ends[1]);
      return false;
    }
    fd = ends[base()];
    close(ends[!base()]);
    if (base() && (prctl(PR_SET_PDEATHSIG, SIGKILL) || getppid() != parent))
      std::_Exit(6);
    // RLIMIT_AS is per process. Keep the sum within the inherited budget.
    rlimit limit;
    if (getrlimit(RLIMIT_AS, &limit) == 0 && limit.rlim_cur != RLIM_INFINITY) {
      limit.rlim_cur /= 2;
      if (setrlimit(RLIMIT_AS, &limit))
        std::_Exit(6);
    }
    if (step())
      reader = std::thread([this] { drain(); });
    return true;
  }

  void publish(std::vector<char> &data) {
    char tag = 'B';
    if (!transfer(&tag, 1, true) || !transfer(data.data(), width, true))
      std::_Exit(6);
  }

  std::vector<char> next() {
    std::unique_lock lock(mutex);
    ready.wait(lock, [&] { return !pending.empty(); });
    if (pending.front().empty()) {
      if (exhausted)
        forwardResult();
      pending.pop_front();
      return {};
    }
    auto data = std::move(pending.front());
    pending.pop_front();
    return data;
  }

  void claim(bool definite = true) {
    if (base()) {
      if (won)
        return;
      char tag = definite ? 'W' : 'E';
      if (!transfer(&tag, 1, true) || !transfer(&tag, 1, false))
        std::_Exit(6);
      won = true;
    } else if (step()) {
      std::unique_lock lock(mutex);
      // A winning base exits the whole run from the reader.
      if (won) {
        lock.unlock();
        reader.join(); // forwardResult exits the process
        std::_Exit(6);
      }
      stopping = true;
      lock.unlock();
      kill(child, SIGKILL);
      reader.join();
      rusage usage{};
      while (wait4(child, nullptr, 0, &usage) < 0 && errno == EINTR) {}
      peak = usage.ru_maxrss;
      close(fd);
      child = -1;
    }
  }
};
} // namespace vereda::driver
