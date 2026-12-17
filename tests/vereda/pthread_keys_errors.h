// Stage walker: exercise key and value preservation across TLS failures.
#include <assert.h>
#include <errno.h>
#include <pthread.h>

extern void __VERIFIER_assume(int);

static pthread_key_t key;
static int old, replacement, observed, expected;

static void cleanup(void *value) {
  observed = value == &old ? 1 : 2;
}

static void *worker(void *arg) {
  __VERIFIER_assume(pthread_setspecific(key, &old) == 0);
  int rc = pthread_setspecific(key, &replacement);
  expected = rc ? 1 : 2;
  assert(rc == 0 || rc == ENOMEM);
  assert(pthread_getspecific(key) == (rc ? &old : &replacement));
#ifdef REQUIRE_SET
  assert(rc != ENOMEM);
#endif
  return 0;
}

int main(void) {
  pthread_t t;
  key = 123;
  int rc = pthread_key_create(&key, cleanup);
  assert(rc == 0 || rc == EAGAIN || rc == ENOMEM);
  if (rc) {
    assert(key == 123);
#ifdef REJECT_CREATE_ERROR
    assert(rc != REJECT_CREATE_ERROR);
#endif
    return 0;
  }
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  assert(observed == expected);
  pthread_key_t local = 456;
  rc = pthread_key_create(&local, 0);
  if (rc) assert(local == 456);
  return 0;
}
