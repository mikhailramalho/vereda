// RUN: -m32
// RUN: -m64
// EXPECT: dereference failure: invalid shared access
// EXPECT: ^VERIFICATION FAILED$
// The ledger must still diagnose the out-of-bounds store.
#include <pthread.h>
static void *worker(void *p) {
  ((int *)p)[1] = 0;
  return 0;
}
int main(void) {
  pthread_t t;
  int x;
  pthread_create(&t, 0, worker, &x);
  pthread_join(t, 0);
  return 0;
}
