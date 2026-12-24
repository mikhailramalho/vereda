// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: Static race check
// EXPECT: ^TRUE$
// Both sides of a join carry numbers through helpers and a thread argument.
#include <pthread.h>
#include <stdint.h>
#include <stdatomic.h>
static atomic_uint result;
__attribute__((noinline)) static void *pick(int c, void *a, void *b) {
  return c ? a : b;
}
__attribute__((noinline)) static uintptr_t decode(void *p) {
  return (uintptr_t)p;
}
static void *worker(void *arg) {
  atomic_fetch_add(&result, decode(arg));
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, (void *)7);
  for (uintptr_t i = 0; i < 3; ++i)
    pthread_create(&t, 0, worker, pick(i % 2, (void *)i, (void *)(i + 1)));
}
