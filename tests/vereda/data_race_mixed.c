// RUN: --ub-data-race-check
// RUN: --ub-checks
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: data race with main
#include <pthread.h>

int shared;
static void *worker(void *arg) {
  __atomic_store_n(&shared, 1, __ATOMIC_SEQ_CST);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  return shared;
}
