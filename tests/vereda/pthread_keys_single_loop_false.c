// RUN: --k-induction
// EXPECT: ^VERIFICATION FAILED$
// One thread: a key deleted in the loop is no longer valid after it.
#include <assert.h>
#include <errno.h>
#include <pthread.h>
#ifdef VEREDA_NATIVE
static int left = 3;
static int __VERIFIER_nondet_int(void) { return left-- > 0; }
#else
int __VERIFIER_nondet_int(void);
#endif
int main(void) {
  int x;
  pthread_key_t k;
  while (__VERIFIER_nondet_int()) {
    if (pthread_key_create(&k, 0)) return 0;
    assert(pthread_getspecific(k) == 0);
    assert(pthread_setspecific(k, &x) != EINVAL);
    pthread_key_delete(k);
    assert(pthread_setspecific(k, &x) != EINVAL);
  }
  return 0;
}
