// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <pthread.h>

static pthread_key_t key;
static int value;

static _Thread_local int marker;

static void cleanup(void *p) {
  assert(p == &value);
  assert(pthread_getspecific(key) == 0);
  assert(marker == 42);
}

int main(void) {
  if (pthread_key_create(&key, cleanup)) return 0;
  if (pthread_setspecific(key, &value)) return 0;
  marker = 42;
  pthread_exit(0);
}
