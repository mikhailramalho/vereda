// Signals a program sends itself. The handler of each signal is kept in a
// table, and raise and its relatives run it before they return (C17 7.14.2.1).
// ir renames the program's calls to these functions, and only in a program
// that can send itself a signal; it also places the calls to
// __vereda_signal_abort, _assert, _left, _arm and _opaque and to
// __vereda_sigevent and its relatives. A signal from outside the program is
// not considered. What is not modelled calls __vereda_signal_unsupported,
// where the walk answers UNKNOWN: a handler that could run at any later
// point, a signal mask the program sets, and SA_SIGINFO.
#include <aio.h>
#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>

int __VERIFIER_nondet_int(void);
void __VERIFIER_assume(int);
void __vereda_input_memory(void *, size_t);
void __vereda_signal_unsupported(void);
void __vereda_assert_handled(void);

typedef void (*handler)(int);
typedef unsigned long long signals; // signal s is bit s - 1

// Kept with the flags of a handler sigaction installed, whose sa_mask may
// block any signal while it runs. The kernel has no flag of this value.
#define MASKED 0x100

#define GAI_NOWAIT 1 // <netdb.h> has it for _GNU_SOURCE only

static handler handlers[65];
static int flags[65];
static signals running; // blocked, as their handler runs
static signals pending; // sent while blocked
static signals armed;   // may arrive at any point from now on
static _Bool inMasked;  // in a handler installed by sigaction
static _Bool opaque;    // the program changed its signal mask

#define BIT(s) (1ull << ((s) - 1))

static _Bool isFunction(handler h) { return h != SIG_DFL && h != SIG_IGN; }

static _Bool ignoredByDefault(int s) {
  return s == SIGCHLD || s == SIGCONT || s == SIGURG || s == SIGWINCH;
}

// glibc keeps 32 and 33 for itself.
static _Bool valid(int s) { return s >= 1 && s <= 64 && s != 32 && s != 33; }

static void set(int s, handler h, int f) {
  if (isFunction(h) && (armed & BIT(s)))
    __vereda_signal_unsupported();
  // Ignoring a signal discards a pending one (POSIX 2.4.3).
  if (h == SIG_IGN || (h == SIG_DFL && ignoredByDefault(s)))
    pending &= ~BIT(s);
  handlers[s] = h;
  flags[s] = f;
}

static handler install(int s, handler h, int f) {
  if (!valid(s) || s == SIGKILL || s == SIGSTOP || h == SIG_ERR) {
    errno = EINVAL;
    return SIG_ERR;
  }
  handler old = handlers[s];
  set(s, h, f);
  return old;
}

// glibc's signal has BSD behaviour: the handler stays installed and the
// signal is blocked while it runs. A program compiled for strict ISO C or
// XSI calls __sysv_signal: the handler is reset first and nothing is blocked.
handler __vereda_signal(int s, handler h) { return install(s, h, SA_RESTART); }
handler __vereda_sysv_signal(int s, handler h) {
  return install(s, h, SA_RESETHAND | SA_NODEFER | SA_INTERRUPT);
}

int __vereda_sigaction(int s, const struct sigaction *act, struct sigaction *old) {
  if (!valid(s) || (act && (s == SIGKILL || s == SIGSTOP))) {
    errno = EINVAL;
    return -1;
  }
  handler h = handlers[s];
  int f = flags[s];
  if (act)
    set(s, act->sa_handler, act->sa_flags | MASKED);
  if (old) {
    __vereda_input_memory(old, sizeof *old); // sa_mask is not kept
    old->sa_handler = h;
    old->sa_flags = f & ~MASKED;
  }
  return 0;
}

// Not inlined: ir finds the targets of the call by this function's name.
__attribute__((noinline)) void __vereda_signal_call(int s, handler h) {
  if (h == SIG_IGN)
    return;
  if (h == SIG_DFL) {
    if (ignoredByDefault(s))
      return;
    if (s == SIGSTOP || s == SIGTSTP || s == SIGTTIN || s == SIGTTOU) {
      // The process goes on here once another one sends SIGCONT.
      if (isFunction(handlers[SIGCONT]))
        __vereda_signal_unsupported();
      return;
    }
    abort();
  }
  h(s);
}

// ir defines __vereda_signal_send, which calls the first of these when signal
// alone installs handlers and no handler can send a signal, and else the
// second. The first writes nothing itself, so an inductive step keeps all it
// knows of the table.
void __vereda_signal_send(int s);
void __vereda_signal_direct(int s) { __vereda_signal_call(s, handlers[s]); }

static void run(int s) {
  handler h = handlers[s];
  int f = flags[s];
  if (!isFunction(h)) {
    __vereda_signal_call(s, h);
    return;
  }
  if (f & SA_SIGINFO)
    __vereda_signal_unsupported();
  if (f & SA_RESETHAND)
    handlers[s] = SIG_DFL;
  signals before = running;
  _Bool outer = inMasked;
  if (!(f & SA_NODEFER))
    running |= BIT(s);
  if (f & MASKED)
    inMasked = 1;
  __vereda_signal_call(s, h);
  running = before;
  inMasked = outer;
}

void __vereda_signal_nested(int s) {
  if (running & BIT(s)) {
    if (s > 32) // each is queued, not only one
      __vereda_signal_unsupported();
    pending |= BIT(s);
    return;
  }
  if (inMasked)
    __vereda_signal_unsupported();
  do {
    pending &= ~BIT(s);
    run(s);
  } while (pending & BIT(s));
}

// Send s to the program itself; an error number, or 0.
static int deliver(int s) {
  if (s == 0)
    return 0;
  if (!valid(s))
    return EINVAL;
  if (s == SIGKILL)
    abort();
  if (opaque)
    __vereda_signal_unsupported();
  __vereda_signal_send(s);
  return 0;
}

int __vereda_raise(int s) {
  int e = deliver(s);
  if (!e)
    return 0;
  errno = e;
  return -1;
}

// t is the only thread: these functions keep state, so the walk refuses them
// in a program with more.
int __vereda_pthread_kill(pthread_t t, int s) { return deliver(s); }

// The process id is any positive number. ir makes getpid return it in a
// program that calls kill and starts no other process.
int __vereda_getpid(void) {
  static int self;
  if (!self) {
    self = __VERIFIER_nondet_int();
    __VERIFIER_assume(self > 0);
  }
  return self;
}

static int killOther(pid_t pid, int s) {
  if (pid < -1 && s) // may be the program's own group
    __vereda_signal_unsupported();
  if (__VERIFIER_nondet_int())
    return 0;
  errno = __VERIFIER_nondet_int();
  return -1;
}

int __vereda_kill(pid_t pid, int s) {
  return pid == 0 || pid == __vereda_getpid() ? __vereda_raise(s) : killOther(pid, s);
}

// In a program that also starts processes, getpid and fork give any number,
// so a positive pid may be the program or not.
int __vereda_kill_forked(pid_t pid, int s) {
  if (pid == 0)
    return __vereda_raise(s);
  if (pid > 0 && valid(s) && isFunction(handlers[s]))
    __vereda_signal_unsupported();
  return killOther(pid, s);
}

// Before each abort: the handler of SIGABRT runs, and the program ends when
// it returns (C17 7.22.4.1). glibc's versions differ in what abort does to a
// blocked SIGABRT.
void __vereda_signal_abort(void) {
  if (!isFunction(handlers[SIGABRT]))
    return;
  if (running & BIT(SIGABRT))
    __vereda_signal_unsupported();
  deliver(SIGABRT);
}

// Before a failing assert, which calls abort once it has reported.
void __vereda_signal_assert(void) {
  if (isFunction(handlers[SIGABRT]))
    __vereda_assert_handled();
}

// After a call that may have run a handler: a longjmp out of the handler is
// in flight. Whether it unblocks the signal depends on the setjmp.
void __vereda_signal_left(char jump) {
  if (jump)
    __vereda_signal_unsupported();
}

// Before a call that makes signal s arrive later, at any point.
void __vereda_signal_arm(int s) {
  if (!valid(s))
    return;
  if (opaque || isFunction(handlers[s]))
    __vereda_signal_unsupported();
  armed |= BIT(s);
}

// Before a call that changes or reads the signal mask, or takes a signal.
void __vereda_signal_opaque(void) {
  if (armed || running)
    __vereda_signal_unsupported();
  opaque = 1;
}

// Before a call that notifies the program as e says.
void __vereda_sigevent(const struct sigevent *e) {
  if (!e || e->sigev_notify == SIGEV_NONE)
    return;
  if (e->sigev_notify == SIGEV_THREAD)
    __vereda_signal_unsupported();
  __vereda_signal_arm(e->sigev_signo);
}

void __vereda_sigevent_aio(const struct aiocb *cb) { __vereda_sigevent(&cb->aio_sigevent); }

void __vereda_sigevent_lio(int mode, struct aiocb *const *list, int n, const struct sigevent *e) {
  for (int i = 0; i < n; ++i)
    if (list[i])
      __vereda_sigevent_aio(list[i]);
  if (mode == LIO_NOWAIT)
    __vereda_sigevent(e);
}

void __vereda_sigevent_gai(int mode, void *list, int n, const struct sigevent *e) {
  if (mode == GAI_NOWAIT)
    __vereda_sigevent(e);
}

// The signal sets, so that filling in the sa_mask of a struct sigaction leaves
// its other fields as they are. glibc keeps signal s in bit s - 1.
#define WORD (8 * sizeof(unsigned long))

static unsigned long *word(const sigset_t *set, int s) {
  return (unsigned long *)set + (s - 1) / WORD;
}

static int invalid(void) {
  errno = EINVAL;
  return -1;
}

int sigemptyset(sigset_t *set) {
  if (!set)
    return invalid();
  *set = (sigset_t){0};
  return 0;
}

int sigfillset(sigset_t *set) {
  if (!set)
    return invalid();
  *set = (sigset_t){0};
  for (int s = 1; s <= 64; ++s)
    if (valid(s))
      *word(set, s) |= 1ul << (s - 1) % WORD;
  return 0;
}

int sigaddset(sigset_t *set, int s) {
  if (!set || !valid(s))
    return invalid();
  *word(set, s) |= 1ul << (s - 1) % WORD;
  return 0;
}

int sigdelset(sigset_t *set, int s) {
  if (!set || !valid(s))
    return invalid();
  *word(set, s) &= ~(1ul << (s - 1) % WORD);
  return 0;
}

int sigismember(const sigset_t *set, int s) {
  if (!set || s < 1 || s > 64)
    return invalid();
  return *word(set, s) >> (s - 1) % WORD & 1;
}
