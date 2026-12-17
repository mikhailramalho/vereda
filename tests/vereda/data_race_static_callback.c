// RUN: --property no-data-race
// EXPECT-NOT: Static race
// EXPECT: ^UNKNOWN$
// An opaque callee can invoke the callback on the escaped global.
#include <pthread.h>

extern void invoke(void (*fn)(int *), int *arg);
int shared;
static void set(int *p) { *p = 1; }

static void *worker(void *arg) {
  invoke(set, &shared);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  return shared;
}
