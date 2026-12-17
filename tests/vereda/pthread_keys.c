// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <limits.h>
#include <pthread.h>

static pthread_key_t key, deleted;
static int calls, main_value, worker_value;

static void cleanup(void *value) {
  assert(value == &worker_value);
  assert(pthread_getspecific(key) == 0);
  ++calls;
  pthread_setspecific(key, value);
}

static void *worker(void *arg) {
  assert(pthread_getspecific(key) == 0);
  pthread_setspecific(key, &worker_value);
  pthread_setspecific(deleted, &main_value);
  pthread_key_delete(deleted);
  pthread_exit(0);
}

int main(void) {
  pthread_t t;
  pthread_key_create(&key, cleanup);
  pthread_key_create(&deleted, cleanup);
  pthread_setspecific(key, &main_value);
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  assert(pthread_getspecific(key) == &main_value);
  assert(calls == PTHREAD_DESTRUCTOR_ITERATIONS);
  return 0;
}
