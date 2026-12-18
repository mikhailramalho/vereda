// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The reader is walked first. It uses the key only after publication.
#include <assert.h>
#include <pthread.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_key_t key;
static int ready, value;

static void *use(void *arg) {
  pthread_mutex_lock(&lock);
  if (ready) {
    assert(pthread_getspecific(key) == 0);
    assert(pthread_setspecific(key, &value) == 0);
    assert(pthread_getspecific(key) == &value);
  }
  pthread_mutex_unlock(&lock);
  return 0;
}

static void *publish(void *arg) {
  pthread_mutex_lock(&lock);
  assert(pthread_key_create(&key, 0) == 0);
  assert(pthread_setspecific(key, &value) == 0);
  ready = 1;
  pthread_mutex_unlock(&lock);
  return 0;
}

int main(void) {
  pthread_t a, b;
  pthread_create(&a, 0, use, 0);
  pthread_create(&b, 0, publish, 0);
  pthread_join(a, 0);
  pthread_join(b, 0);
}
