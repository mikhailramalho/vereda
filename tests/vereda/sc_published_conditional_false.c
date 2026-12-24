// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// The last syntactic store does not run on every path.
#include "sc_posix_review.h"
#ifdef VEREDA_NATIVE
static int __VERIFIER_nondet_int(void) { return 0; }
#else
extern int __VERIFIER_nondet_int(void);
#endif

static void *worker(void *p) {
  A(*(volatile int *)p == 1);
  return 0;
}

int main(void) {
  pthread_t thread;
  volatile int arg = 0;
  if (__VERIFIER_nondet_int()) arg = 1;
  pthread_create(&thread, 0, worker, (void *)&arg);
  pthread_join(thread, 0);
}
