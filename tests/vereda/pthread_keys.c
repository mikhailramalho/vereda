// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <limits.h>
#include <pthread.h>

extern void __VERIFIER_assume(int);

static pthread_key_t key, deleted;
static int calls, main_value, worker_value;

static void cleanup(void *value) {
  assert(value == &worker_value);
  assert(pthread_getspecific(key) == 0);
  ++calls;
  __VERIFIER_assume(pthread_setspecific(key, value) == 0);
}

static void *worker(void *arg) {
  assert(pthread_getspecific(key) == 0);
  __VERIFIER_assume(pthread_setspecific(key, &worker_value) == 0);
  __VERIFIER_assume(pthread_setspecific(deleted, &main_value) == 0);
  pthread_key_delete(deleted);
  pthread_exit(0);
}

int main(void) {
  pthread_t t;
  __VERIFIER_assume(pthread_key_create(&key, cleanup) == 0);
  __VERIFIER_assume(pthread_key_create(&deleted, cleanup) == 0);
  __VERIFIER_assume(pthread_setspecific(key, &main_value) == 0);
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  assert(pthread_getspecific(key) == &main_value);
  assert(calls == PTHREAD_DESTRUCTOR_ITERATIONS);
  return 0;
}
