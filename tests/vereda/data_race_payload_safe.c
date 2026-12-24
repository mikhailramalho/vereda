// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT: Static race check
// EXPECT: ^TRUE$
// The worker uses the opaque argument as a number.
#include <pthread.h>
#include <stdint.h>
#include <stdatomic.h>
static atomic_uint result;
static void *worker(void *arg) {
  atomic_fetch_add(&result, (uintptr_t)arg);
  return 0;
}
int main(void) {
  pthread_t t;
  for (uintptr_t i = 0; i < 3; ++i)
    pthread_create(&t, 0, worker, (void *)i);
}
