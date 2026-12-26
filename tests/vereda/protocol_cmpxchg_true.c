// RUN: -m32 --unwind 3 --property-file %S/properties/no-data-race.prp
// RUN: -m64 --unwind 3 --property-file %S/properties/no-data-race.prp
// EXPECT: ^TRUE$
// EXPECT: Protocol invariant excludes every conflicting access pair
#include <pthread.h>
#include <stdatomic.h>
atomic_int guard;
int data;
static void *worker(void *arg) {
  for (;;) {
    int expected = 0;
    if (atomic_compare_exchange_strong(&guard, &expected, 1)) {
      data = 1;
      atomic_store(&guard, 0);
    }
  }
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  for (;;) {
    int expected = 0;
    if (atomic_compare_exchange_strong(&guard, &expected, 1)) {
      data = 2;
      atomic_store(&guard, 0);
    }
  }
}
