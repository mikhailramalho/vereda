// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// After slot reuse glibc visits a before b despite creation order. The other key stays set until its own turn.
#include <assert.h>
#include <pthread.h>

extern void __VERIFIER_assume(int);

static pthread_key_t a, b;
static int first, second, order;

static void cleanup(void *value) {
  pthread_key_t other = value == &first ? b : a;
  assert((pthread_getspecific(other) == 0) == (order != 0));
  order = 10 * order + (value == &first ? 1 : 2);
}

static void *worker(void *arg) {
  __VERIFIER_assume(pthread_setspecific(a, &first) == 0);
  __VERIFIER_assume(pthread_setspecific(b, &second) == 0);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_key_t old;
  __VERIFIER_assume(pthread_key_create(&old, 0) == 0);
  __VERIFIER_assume(pthread_key_create(&b, cleanup) == 0);
  pthread_key_delete(old);
  __VERIFIER_assume(pthread_key_create(&a, cleanup) == 0);
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  assert(order == 12);
  return 0;
}
