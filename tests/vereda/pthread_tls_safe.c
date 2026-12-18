// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: --property-file %S/properties/no-data-race.prp
// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"

static _Thread_local int values[2] = {3, 7};
static __thread int count;

static void bump(int *p) {
  ++*p;
  ++count;
}

static void *worker(void *arg) {
  if (count || values[1] != 7) reach_error();
  bump(&values[1]);
  if (count != 1 || values[1] != 8) reach_error();
  return 0;
}

int main(void) {
  pthread_t a, b;
  values[1] = 42;
  pthread_create(&a, 0, worker, 0);
  pthread_create(&b, 0, worker, 0);
  pthread_join(a, 0);
  pthread_join(b, 0);
  if (count || values[1] != 42) reach_error();
}
