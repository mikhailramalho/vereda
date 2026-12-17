// RUN: --memory-model tso --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
extern void reach_error(void);

int x, y, result;

void *worker(void *arg) {
  __atomic_store_n(&x, 1, __ATOMIC_SEQ_CST);
  result = y;
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  __atomic_store_n(&y, 1, __ATOMIC_SEQ_CST);
  int r = x;
  pthread_join(t, 0);
  if (!r && !result) reach_error();
}
