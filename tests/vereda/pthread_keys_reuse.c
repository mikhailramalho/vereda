// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <pthread.h>

static int old, replacement, observed;
static void cleanup(void *value) {
  assert(value == &replacement);
  ++observed;
}

static void *worker(void *arg) {
  pthread_key_t first, next;
  assert(pthread_key_create(&first, cleanup) == 0);
  assert(pthread_setspecific(first, &old) == 0);
  pthread_key_delete(first);
  assert(pthread_key_create(&next, cleanup) == 0);
  assert(first == next);
  assert(pthread_getspecific(next) == 0);
  assert(pthread_setspecific(next, &replacement) == 0);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  assert(observed == 1);
  return 0;
}
