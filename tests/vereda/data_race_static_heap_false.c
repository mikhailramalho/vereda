// Racy twin of data_race_static_heap_safe.c: one worker writes to the shared
// heap array while the other reads it without synchronization (#15).
// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check
// EXPECT: ^FALSE_DATARACE$
#include <pthread.h>
#include <stdlib.h>

int *arr;

static void *writer(void *arg) {
  (void)arg;
  arr[0] = 42;
  return 0;
}

static void *reader(void *arg) {
  (void)arg;
  int x = arr[0];
  (void)x;
  return 0;
}

int main(void) {
  arr = malloc(2 * sizeof(int));
  if (!arr)
    return 0;
  arr[0] = 0;
  pthread_t t1, t2;
  pthread_create(&t1, 0, writer, 0);
  pthread_create(&t2, 0, reader, 0);
  pthread_join(t1, 0);
  pthread_join(t2, 0);
  return 0;
}
