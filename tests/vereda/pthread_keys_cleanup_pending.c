// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION UNKNOWN
#include <assert.h>
#include <pthread.h>

// A new callback with a non-null association cannot silently disappear.
static pthread_key_t first, next;
static int value;

static void finish(void *p) { assert(0); }

static void install(void *p) {
  pthread_key_create(&next, finish);
  pthread_setspecific(next, p);
}

static void *worker(void *arg) {
  pthread_setspecific(first, &value);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_key_create(&first, install);
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
