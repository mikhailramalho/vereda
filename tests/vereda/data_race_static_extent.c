// RUN: --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --ub-data-race-check --prune-const-writes
// EXPECT-NOT: Static race
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// A constant offset alone cannot separate accesses outside an object.
#include <pthread.h>

int cells[2], other;
static void *worker(void *arg) {
  *(cells + 2) = 1;
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  return other;
}
