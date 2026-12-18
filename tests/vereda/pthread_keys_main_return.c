// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <pthread.h>

extern int __VERIFIER_nondet_int(void);
static pthread_key_t key;
static int value;

static void cleanup(void *p) {
  assert(0);
}

int main(void) {
  if (pthread_key_create(&key, cleanup)) return 0;
  if (pthread_setspecific(key, &value)) return 0;
  // Only the path returning from main still has a live non-null value.
  if (__VERIFIER_nondet_int()) return 0;
  pthread_key_delete(key);
  pthread_exit(0);
}
