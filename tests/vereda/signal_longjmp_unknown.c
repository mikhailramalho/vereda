// RUN: --unwind 4 --property unreach-call
// EXPECT: ^VERIFICATION UNKNOWN
// A longjmp out of a handler is not modelled.
#include <setjmp.h>
#include <stdlib.h>
#include <signal.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static jmp_buf env;
static void h(int s) { longjmp(env, 1); }
int main(void) {
  signal(SIGABRT, h);
  if (setjmp(env))
    reach_error();
  else
    abort();
  return 0;
}
