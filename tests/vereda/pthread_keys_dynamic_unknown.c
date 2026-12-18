// EXPECT: ^VERIFICATION UNKNOWN
// An unresolved destructor is not a null callback.
#include <pthread.h>

extern int __VERIFIER_nondet_int(void);
extern void missing(void *);
static pthread_key_t key;
static int value;

static void *worker(void *arg) {
  pthread_setspecific(key, &value);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_key_create(&key, __VERIFIER_nondet_int() ? missing : 0);
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
