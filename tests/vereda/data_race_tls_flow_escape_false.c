// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check
// EXPECT: ^FALSE_DATARACE$
// A TLS address leaves the creating thread through a helper's return.
#include <pthread.h>
static _Thread_local int slot;
__attribute__((noinline)) static int *address(void) { return &slot; }
static void *worker(void *p) { ++*(int *)p; return 0; }
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, address());
  ++slot;
  pthread_join(t, 0);
}
