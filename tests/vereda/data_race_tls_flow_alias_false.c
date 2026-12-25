// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check|Protocol invariant
// EXPECT: ^FALSE_DATARACE$
// A shared alternative remains subject to the conflict check.
// Both workers may select right, even when the TLS alternative is unsupported.
#include <pthread.h>
static _Thread_local int left[2];
static int right[2];
extern int __VERIFIER_nondet_int(void);
__attribute__((noinline)) static int *pick(int *a, int *b) {
  return __VERIFIER_nondet_int() ? a : b;
}
__attribute__((noinline)) static void bump(int *p) {
  ++*p;
}
static void *worker(void *arg) {
  bump(pick(&left[1], &right[0]));
  return 0;
}
int main(void) {
  pthread_t t;
  for (int i = 0; i < 2; ++i)
    pthread_create(&t, 0, worker, 0);
}
