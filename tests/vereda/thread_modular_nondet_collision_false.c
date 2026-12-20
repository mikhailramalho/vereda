// RUN: --k-induction --property-file %S/properties/no-overflow.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
#include <pthread.h>
#include <limits.h>
static volatile int zero;
static int shared;
// A defined verifier-named function has ordinary C semantics.
__attribute__((noinline)) int __VERIFIER_nondet_interference_0(void) {
  return zero;
}
static void *writer(void *arg) {
  shared = INT_MAX;
  return 0;
}
static void *reader(void *arg) {
  volatile int result = shared + 1;
  return 0;
}
int main(void) {
  if (__VERIFIER_nondet_interference_0()) return 0;
  pthread_t a, b;
  pthread_create(&a, 0, writer, 0);
  pthread_join(a, 0);
  pthread_create(&b, 0, reader, 0);
  pthread_join(b, 0);
  return 0;
}
