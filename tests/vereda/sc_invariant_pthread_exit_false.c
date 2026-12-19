// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT-NOT: Thread invariant excludes all error calls
// EXPECT: ^VERIFICATION FAILED$
// The worker may skip pthread_exit and store 2.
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
  if (__VERIFIER_nondet_int())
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
