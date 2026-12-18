// EXPECT: ^VERIFICATION SUCCESSFUL$
// Both orders are permitted. The other key stays set until its own turn.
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
  __VERIFIER_assume(pthread_key_create(&a, cleanup) == 0);
  __VERIFIER_assume(pthread_key_create(&b, cleanup) == 0);
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  assert(order == 12 || order == 21);
  return 0;
}
