// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <pthread.h>

extern int __VERIFIER_nondet_int(void);
static pthread_key_t key;
static int value;

static void cleanup(void *p) {
  assert(p != &value);
}

static void *worker(void *arg) {
  pthread_setspecific(key, &value);
  pthread_exit(0);
}

int main(void) {
  pthread_t t;
  pthread_key_create(&key, __VERIFIER_nondet_int() ? cleanup : 0);
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
