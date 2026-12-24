// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check
// EXPECT: ^FALSE_DATARACE$
// A private pointer slot can hold the address of shared data.
#include <pthread.h>
static int shared;
_Thread_local int *volatile slot;
static void *worker(void *arg) {
  slot = &shared;
  ++*slot;
  return 0;
}
int main(void) {
  pthread_t t;
  for (int i = 0; i < 2; ++i)
    pthread_create(&t, 0, worker, 0);
}
