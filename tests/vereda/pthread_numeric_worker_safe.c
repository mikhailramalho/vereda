// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^TRUE$
// Preserve the entire value across the spawn and through a pointer join.
#include <pthread.h>
#include <stdint.h>
extern void reach_error(void);
extern unsigned long __VERIFIER_nondet_ulong(void);
static uintptr_t result;
static void *worker(void *arg) {
  result = (uintptr_t)arg;
  return 0;
}
int main(void) {
  pthread_t t;
  uintptr_t n = __VERIFIER_nondet_ulong();
  void *arg = n & 1 ? (void *)n : (void *)(n + 1);
  pthread_create(&t, 0, worker, arg);
  pthread_join(t, 0);
  if (result != (n | 1))
    reach_error();
}
