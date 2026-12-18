// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[cleanup\.assertion\.1\]
#include <assert.h>
#include <pthread.h>

static pthread_key_t key;
static int value;

static void cleanup(void *p) {
  assert(0);
}

int main(void) {
  pthread_key_create(&key, cleanup);
  pthread_setspecific(key, &value);
  pthread_exit(0);
}
