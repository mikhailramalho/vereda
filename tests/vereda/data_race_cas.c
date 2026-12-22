// RUN: --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --ub-data-race-check --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The compare-exchange always fails, so both threads only read.
#include <pthread.h>

int shared;
static void *worker(void *arg) {
  int expected = 1;
  __atomic_compare_exchange_n(&shared, &expected, 2, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  return shared;
}
