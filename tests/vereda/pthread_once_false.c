// A second pthread_once on the same object does not run the routine again,
// so a is 1 on both paths and the assertion fails only when n is nonzero
// (#755).
// EXPECT: ^VERIFICATION FAILED$
#include <pthread.h>

extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);

int a;
static void inc(void) { a++; }

int main(void) {
  pthread_once_t o = PTHREAD_ONCE_INIT;
  int n = __VERIFIER_nondet_int();
  pthread_once(&o, inc);
  if (n)
    pthread_once(&o, inc);
  __VERIFIER_assert(a == (n ? 2 : 1));
  return 0;
}
