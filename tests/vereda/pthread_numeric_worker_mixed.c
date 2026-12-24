// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: invalid shared pointer escape
// A second create passes an address to the same worker. A numeric first
// argument alone cannot certify the worker's entire argument flow.
#include <pthread.h>
#include <stdint.h>
extern unsigned long __VERIFIER_nondet_ulong(void);
static uintptr_t result;
static void *worker(void *arg) {
  result = (uintptr_t)arg;
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, (void *)__VERIFIER_nondet_ulong());
  pthread_join(t, 0);
  pthread_create(&t, 0, worker, &result);
  pthread_join(t, 0);
  return result != 0;
}
