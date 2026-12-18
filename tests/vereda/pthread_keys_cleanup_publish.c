// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <pthread.h>

// A key created in the first cleanup is used by a later worker.
static pthread_key_t first, next;
static int value, calls;

static void finish(void *p) {
  assert(p == &value);
  assert(pthread_getspecific(next) == 0);
  ++calls;
}

static void install(void *p) {
  assert(pthread_key_create(&next, finish) == 0);
  assert(pthread_getspecific(next) == 0);
}

static void *publish(void *arg) {
  assert(pthread_setspecific(first, &value) == 0);
  return 0;
}

static void *use(void *arg) {
  assert(pthread_setspecific(next, &value) == 0);
  return 0;
}

int main(void) {
  pthread_t a, b;
  assert(pthread_key_create(&first, install) == 0);
  pthread_create(&a, 0, publish, 0);
  pthread_join(a, 0);
  assert(calls == 0);
  pthread_create(&b, 0, use, 0);
  pthread_join(b, 0);
  assert(calls == 1);
}
