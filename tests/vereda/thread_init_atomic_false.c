// RUN: -m32 --ub-uninit-check
// RUN: -m64 --ub-uninit-check
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: read of uninitialised memory
#include <pthread.h>
void *worker(void *p) {
  int expected = 2;
  __atomic_compare_exchange_n((int *)p, &expected, 3, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
  return 0;
}
int main(void) {
  pthread_t t;
  int x;
  pthread_create(&t, 0, worker, &x);
  pthread_join(t, 0);
  return 0;
}
