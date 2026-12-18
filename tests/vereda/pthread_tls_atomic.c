// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"

static _Thread_local int slot = 5;
static void *worker(void *arg) {
  if (__atomic_fetch_add(&slot, 1, __ATOMIC_SEQ_CST) != 5) reach_error();
  if (__atomic_load_n(&slot, __ATOMIC_SEQ_CST) != 6) reach_error();
  __atomic_store_n(&slot, 7, __ATOMIC_SEQ_CST);
  return 0;
}

int main(void) {
  pthread_t a, b;
  pthread_create(&a, 0, worker, 0);
  pthread_create(&b, 0, worker, 0);
  pthread_join(a, 0);
  pthread_join(b, 0);
  if (slot != 5) reach_error();
}
