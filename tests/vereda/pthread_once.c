// pthread_once runs its routine the first time a pthread_once_t is used and
// never again, whatever routine a later call names; each object keeps its
// own flag (#755).
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>

extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);

int a, b;
static void inc_a(void) { a++; }
static void inc_b(void) { b++; }

pthread_once_t y = PTHREAD_ONCE_INIT;

int main(void) {
  pthread_once_t x = PTHREAD_ONCE_INIT;
  if (__VERIFIER_nondet_int())
    pthread_once(&x, inc_a);
  int r = pthread_once(&x, inc_a);
  pthread_once(&x, inc_b);
  pthread_once(&y, inc_b);
  pthread_once(&y, inc_b);
  __VERIFIER_assert(r == 0);
  __VERIFIER_assert(a == 1);
  __VERIFIER_assert(b == 1);
  return 0;
}
