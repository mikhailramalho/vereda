// RUN: -m32 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#include <stdlib.h>
void reach_error(void) { abort(); }
#ifdef NATIVE_TEST
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
void __VERIFIER_atomic_begin(void) { pthread_mutex_lock(&lock); }
void __VERIFIER_atomic_end(void) { pthread_mutex_unlock(&lock); }
#else
void __VERIFIER_atomic_begin(void);
void __VERIFIER_atomic_end(void);
#endif
static unsigned long long value;
static void *worker(void *p) {
  __VERIFIER_atomic_begin();
  value += 1;
  __VERIFIER_atomic_end();
  return 0;
}
int main(void) {
  pthread_t a, b;
  pthread_create(&a, 0, worker, 0);
  pthread_create(&b, 0, worker, 0);
  pthread_join(a, 0); pthread_join(b, 0);
  if (value != 2) reach_error();
  return 0;
}
