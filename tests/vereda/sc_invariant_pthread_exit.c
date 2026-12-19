// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: Thread invariant excludes all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The worker ends at pthread_exit, so it never stores 2.
#include "sc_posix_review.h"
#ifdef VEREDA_NATIVE
static int __VERIFIER_nondet_int(void) { return 0; }
#else
int __VERIFIER_nondet_int(void);
#endif
int x;
void *worker(void *p) {
  while (__VERIFIER_nondet_int())
    x = 1;
  x = 1;
  pthread_exit(0);
  x = 2;
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  A(x == 1);
}
