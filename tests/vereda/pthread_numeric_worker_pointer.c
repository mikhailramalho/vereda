// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: invalid shared pointer escape
// Seeing a numeric use must not exempt an argument that is also dereferenced.
#include <pthread.h>
#include <stdint.h>
extern unsigned long __VERIFIER_nondet_ulong(void);
static uintptr_t result;
static void *worker(void *arg) {
  result = (uintptr_t)arg + *(unsigned *)arg;
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, (void *)__VERIFIER_nondet_ulong());
  pthread_join(t, 0);
  return result != 0;
}
