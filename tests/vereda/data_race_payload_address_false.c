// RUN: -m32 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --property-file %S/properties/no-data-race.prp
// EXPECT-NOT: Static race check
// EXPECT: ^FALSE_DATARACE$
// A helper that converts a number back to an address must not hide a race.
#include <pthread.h>
#include <stdint.h>
static int shared;
__attribute__((noinline)) static void bump(uintptr_t addr) {
  ++*(int *)addr;
}
static void *worker(void *arg) {
  bump((uintptr_t)arg);
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, &shared);
  ++shared;
  pthread_join(t, 0);
}
