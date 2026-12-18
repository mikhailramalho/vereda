// RUN: --unwind 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A private constant initializer requires no loop unwinding.
#include <pthread.h>
extern void __VERIFIER_assert(int);
extern unsigned __VERIFIER_nondet_uint(void);

static void *worker(void *arg) {
  struct pair { int x, y; };
  struct pair a[] = {{1, 2}, {3, 4}, {5, 6}, {7, 8}};
  unsigned i = __VERIFIER_nondet_uint() & 3;
  __VERIFIER_assert(a[i].y == 2 * i + 2);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
