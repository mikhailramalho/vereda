// RUN: --unwind 4 --property unreach-call
// EXPECT: ^VERIFICATION UNKNOWN
// A failing assert calls abort, which runs the handler of SIGABRT.
#include <assert.h>
#include <signal.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static void h(int s) { reach_error(); }
int main(void) {
  signal(SIGABRT, h);
  assert(__VERIFIER_nondet_int());
  return 0;
}
