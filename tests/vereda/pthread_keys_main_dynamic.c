// RUN: -m32
// RUN: -m64 --k-induction
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[cleanup\.assertion\.1\]
#include <assert.h>
#include <pthread.h>

static pthread_key_t key;
static int value;

static void cleanup(void *p) {
  assert(0);
}

extern int __VERIFIER_nondet_int(void);

static void leave(void) {
  pthread_exit(0);
}

int main(void) {
  void (*fn)(void *) = __VERIFIER_nondet_int() ? cleanup : 0;
  pthread_key_create(&key, fn);
  pthread_setspecific(key, &value);
  leave();
}
