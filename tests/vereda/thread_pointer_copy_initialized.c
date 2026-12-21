// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: invalid shared pointer escape
#include <pthread.h>
#include <stdint.h>
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void reach_error(void);
static int x, *slot;
static void *worker(void *p) {
  if (slot != &x) reach_error();
  return 0;
}

int main(void) {
  pthread_t t;
  // Initialized integer-derived addresses require immediate admission.
  int *copy[2] = {&x, (int *)(uintptr_t)__VERIFIER_nondet_ulong()};
  for (unsigned i = 0; i < 2; ++i) slot = copy[i];
  slot = &x;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
