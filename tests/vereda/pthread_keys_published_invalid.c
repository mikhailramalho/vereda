// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION UNKNOWN
#include <assert.h>
#include <pthread.h>

// A future creation cannot justify an earlier use.
static pthread_key_t key;
static int value;

static void *publish(void *arg) {
  pthread_key_create(&key, 0);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_setspecific(key, &value);
  pthread_create(&t, 0, publish, 0);
  pthread_join(t, 0);
}
