// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <pthread.h>

extern void __VERIFIER_assume(int);
static pthread_key_t key;
static int marker, again;
static _Thread_local int value = 5;

static void cleanup(void *p) {
  assert(value == (p == &marker ? 6 : 7));
  if (value++ == 6)
    __VERIFIER_assume(pthread_setspecific(key, &again) == 0);
}

static void *worker(void *arg) {
  value++;
  __VERIFIER_assume(pthread_setspecific(key, &marker) == 0);
  if (arg) pthread_exit(0);
  return 0;
}

int main(void) {
  pthread_t a, b;
  __VERIFIER_assume(pthread_key_create(&key, cleanup) == 0);
  pthread_create(&a, 0, worker, 0);
  pthread_create(&b, 0, worker, &marker);
  pthread_join(a, 0);
  pthread_join(b, 0);
  assert(value == 5);
}
