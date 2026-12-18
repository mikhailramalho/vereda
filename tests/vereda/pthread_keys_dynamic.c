// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The key captures the function loaded at creation, even if it changes later.
#include <assert.h>
#include <pthread.h>

extern unsigned __VERIFIER_nondet_uint(void);
static pthread_key_t key;
static int value, result;
static void (*selected)(void *);

static void first(void *p) {
  assert(p == &value);
  assert(pthread_getspecific(key) == 0);
  result = 1;
}

static void second(void *p) {
  assert(p == &value);
  assert(pthread_getspecific(key) == 0);
  result = 2;
}

static void *worker(void *arg) {
  assert(pthread_setspecific(key, &value) == 0);
  return 0;
}

int main(void) {
  pthread_t t;
  unsigned choice = __VERIFIER_nondet_uint() % 3;
  selected = choice == 1 ? first : choice == 2 ? second : 0;
  assert(pthread_key_create(&key, selected) == 0);
  selected = 0;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  assert(result == choice);
}
