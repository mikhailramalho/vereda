// RUN: --ub-data-race-check=false
// RUN: --ub-checks --ub-data-race-check=false
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>

int shared;
static void *worker(void *arg) {
  shared = 1;
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  shared = 2;
  return 0;
}
