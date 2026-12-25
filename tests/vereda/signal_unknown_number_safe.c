// RUN: --unwind 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <signal.h>
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_error(void);
int main(void) {
  int s = __VERIFIER_nondet_int();
  raise(s); // with no handler: ends or stops the program, or is ignored
  if (s == SIGTERM)
    __VERIFIER_error();
}
