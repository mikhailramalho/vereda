// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check
// EXPECT: ^FALSE_DATARACE$
// Numeric arguments do not make indexed writes private.
#include <pthread.h>
#include <stdint.h>
static int data[2];
static void *worker(void *arg) {
  data[(uintptr_t)arg % 2]++;
  return 0;
}
int main(void) {
  pthread_t t;
  for (uintptr_t i = 0; i < 3; ++i)
    pthread_create(&t, 0, worker, (void *)i);
}
