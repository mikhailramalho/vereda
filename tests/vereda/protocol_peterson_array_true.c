// RUN: -m32 --unwind 3 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --unwind 3 --property-file %S/properties/no-data-race.prp
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_DATARACE$
// Many rounds require a protocol invariant rather than loop unrolling.
// EXPECT: Protocol invariant excludes every conflicting access pair
#include <pthread.h>
#include <stdatomic.h>
atomic_int flag[2], turn;
int data;
static __attribute__((noinline)) int read0(void) { return atomic_load(&flag[0]); }
static __attribute__((noinline)) int read1(void) { return atomic_load(&flag[1]); }
static void *worker(void *arg) {
  for (unsigned i = 0; i < 50000; ++i) {
    atomic_store(&flag[1], 1);
    atomic_store(&turn, 0);
    while (read0() && atomic_load(&turn) == 0) {}
    data = 2;
    atomic_store(&flag[1], 0);
  }
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  for (unsigned i = 0; i < 50000; ++i) {
    atomic_store(&flag[0], 1);
    atomic_store(&turn, 1);
    while (read1() && atomic_load(&turn) == 1) {}
    data = 1;
    atomic_store(&flag[0], 0);
  }
  pthread_join(t, 0);
  return 0;
}
