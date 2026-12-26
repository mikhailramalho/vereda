// RUN: -m32 --ub-uninit-check
// RUN: -m64 --ub-uninit-check
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
void *worker(void *p) {
  __atomic_fetch_add((int *)p, 1, __ATOMIC_SEQ_CST);
  int expected = 2;
  __atomic_compare_exchange_n((int *)p, &expected, 3, 0, __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST);
  return 0;
}
int main(void) {
  pthread_t t;
  int x;
  x = 1;
  __atomic_fetch_add(&x, 1, __ATOMIC_SEQ_CST);
  pthread_create(&t, 0, worker, &x);
  pthread_join(t, 0);
  return 0;
}
