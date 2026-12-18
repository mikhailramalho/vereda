// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>

extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

static void *worker(void *arg) {
  unsigned n = 1 + (__VERIFIER_nondet_uint() & 3);
  struct pair { int x, y; };
  volatile struct pair a[n];
  a[n - 1].y = 12;
  __VERIFIER_assert(a[n - 1].y == 12);
  return 0;
}

int main(void) {
  pthread_t a, b;
  pthread_create(&a, 0, worker, 0);
  pthread_create(&b, 0, worker, 0);
  pthread_join(a, 0);
  pthread_join(b, 0);
}
