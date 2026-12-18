#include <bitwuzla/c/bitwuzla.h>
#include <csignal>
#include <cstdint>
#include <fcntl.h>
#include <sys/time.h>
#include <unistd.h>
extern "C" char __executable_start;
static int fd;
static void tick(int, siginfo_t *, void *raw) {
  auto *uc = static_cast<ucontext_t *>(raw);
  uintptr_t pc = uc->uc_mcontext.gregs[REG_RIP] -
                 reinterpret_cast<uintptr_t>(&__executable_start);
  (void)!write(fd, &pc, sizeof(pc));
}
extern "C" BitwuzlaResult __real_bitwuzla_check_sat(Bitwuzla *);
extern "C" BitwuzlaResult __wrap_bitwuzla_check_sat(Bitwuzla *b) {
  fd = open("pc.bin", O_CREAT | O_WRONLY | O_TRUNC, 0600);
  struct sigaction act = {};
  act.sa_sigaction = tick;
  act.sa_flags = SA_SIGINFO | SA_RESTART;
  sigaction(SIGPROF, &act, nullptr);
  struct itimerval tm = {{0, 10000}, {0, 10000}};
  setitimer(ITIMER_PROF, &tm, nullptr);
  return __real_bitwuzla_check_sat(b);
}
