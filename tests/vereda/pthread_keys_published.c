// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <pthread.h>

// Main is walked before the worker but uses the key after its join.
static pthread_key_t key;
static int value, another;

static void *publish(void *arg) {
  assert(pthread_key_create(&key, 0) == 0);
  assert(pthread_setspecific(key, &value) == 0);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, publish, 0);
  pthread_join(t, 0);
  assert(pthread_getspecific(key) == 0);
  assert(pthread_setspecific(key, &value) == 0);
  assert(pthread_setspecific(key, &another) == 0);
  assert(pthread_getspecific(key) == &another);
  assert(pthread_setspecific(key, 0) == 0);
  assert(pthread_getspecific(key) == 0);
  assert(pthread_key_delete(key) == 0);
}
