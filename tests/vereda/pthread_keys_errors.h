// Stage walker: check the glibc key table and thread-specific blocks.
#include <assert.h>
#include <errno.h>
#include <pthread.h>

#define FOUR(X) X X X X
#define SIXTEEN(X) FOUR(FOUR(X))
#define CREATE pthread_key_create(&slot, 0);

#ifdef EXHAUST
static void *worker(void *arg) { return 0; }

int main(void) {
  pthread_t t;
  pthread_key_t slot;
  SIXTEEN(SIXTEEN(FOUR(CREATE)))
  assert(slot == 1023);
  slot = 123;
  int rc = pthread_key_create(&slot, 0);
  assert(rc == EAGAIN && slot == 123);
#ifdef REQUIRE_CREATE
  assert(rc == 0);
#endif
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  return 0;
}
#else
static pthread_key_t key, next;
static int first, second;

static void *worker(void *arg) {
  assert(pthread_setspecific(key, 0) == 0);
  int rc = pthread_setspecific(key, &first);
  assert(rc == 0 || rc == ENOMEM);
  if (rc) {
    assert(pthread_getspecific(key) == 0);
#ifdef REQUIRE_SET
    assert(rc == 0);
#endif
  } else {
    assert(pthread_setspecific(key, &second) == 0);
    assert(pthread_getspecific(key) == &second);
    pthread_key_delete(key);
    assert(pthread_setspecific(next, &first) == 0);
  }
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_key_t slot;
  SIXTEEN(CREATE)
  SIXTEEN(CREATE)
  assert(pthread_key_create(&key, 0) == 0 && key >= 32);
  assert(pthread_key_create(&next, 0) == 0 && next == key + 1 && next / 32 == key / 32);
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  return 0;
}
#endif
