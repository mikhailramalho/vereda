// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"

// A join orders publication of a function pointer before its use.
static int value;
static void (*callback)(void);
static void publish(void) { value = 42; }
static void *worker(void *arg) {
  callback = publish;
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  callback();
  if (value != 42) reach_error();
  return 0;
}
