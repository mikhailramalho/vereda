// RUN: --property-file %S/properties/unreach-call.prp
// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include "../concurrency_native.h"

int x;

void *worker(void *arg) {
  __asm__ __volatile__("" ::: "memory");
  __atomic_store_n(&x, 3, __ATOMIC_SEQ_CST);
  __atomic_fetch_add(&x, 1, __ATOMIC_SEQ_CST);
  int expected = 4;
  __atomic_compare_exchange_n(&x, &expected, 5, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
  __asm__ __volatile__("" ::: "memory");
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  if (__atomic_load_n(&x, __ATOMIC_SEQ_CST) != 5) reach_error();
}
