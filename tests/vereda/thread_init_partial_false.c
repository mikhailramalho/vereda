// RUN: -m32 --ub-uninit-check
// RUN: -m64 --ub-uninit-check
// EXPECT: read of uninitialised memory
// EXPECT: ^VERIFICATION FAILED$
// An overlapping writer is insufficient when it initializes just one byte.
#include <pthread.h>
static void *worker(void *p) {
  __atomic_fetch_add((int *)p, 1, __ATOMIC_SEQ_CST);
  return 0;
}
int main(void) {
  pthread_t t;
  int x;
  *(unsigned char *)&x = 1;
  pthread_create(&t, 0, worker, &x);
  pthread_join(t, 0);
  return 0;
}
