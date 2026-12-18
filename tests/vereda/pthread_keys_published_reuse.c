// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <pthread.h>

// Deletion in another thread invalidates the old association even
// when the same slot number is immediately reallocated.
static pthread_key_t key;
static int value;

static void *replace(void *arg) {
  assert(pthread_key_delete(key) == 0);
  assert(pthread_key_create(&key, 0) == 0);
  return 0;
}

int main(void) {
  pthread_t t;
  assert(pthread_key_create(&key, 0) == 0);
  assert(pthread_setspecific(key, &value) == 0);
  pthread_create(&t, 0, replace, 0);
  pthread_join(t, 0);
  assert(pthread_getspecific(key) == 0);
  assert(pthread_setspecific(key, &value) == 0);
  assert(pthread_getspecific(key) == &value);
}
