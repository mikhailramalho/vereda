// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: ^FALSE_DATARACE$
// A numeric payload can coincide with a private address. Its use as an
// integer in a helper still participates in an ordinary shared write.
#include <pthread.h>
#include <stdint.h>
extern unsigned long __VERIFIER_nondet_ulong(void);
static uintptr_t shared;
__attribute__((noinline)) static uintptr_t decode(void *arg) {
  return (uintptr_t)arg;
}
static void *worker(void *arg) {
  shared = decode(arg);
  return 0;
}
int main(void) {
  pthread_t t;
  uintptr_t n = __VERIFIER_nondet_ulong();
  pthread_create(&t, 0, worker, (void *)n);
  shared = 0;
  pthread_join(t, 0);
}
