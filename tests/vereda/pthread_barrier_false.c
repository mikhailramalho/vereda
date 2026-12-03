// The count is 1 or 2: a count of 1 lets the wait return, so the failing
// assertion after it is reached only then (#755).
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>

extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

int main(void) {
  pthread_barrier_t b;
  unsigned count = __VERIFIER_nondet_uint() % 2 + 1;
  pthread_barrier_init(&b, NULL, count);
  pthread_barrier_wait(&b);
  __VERIFIER_assert(count == 2);
  return 0;
}
