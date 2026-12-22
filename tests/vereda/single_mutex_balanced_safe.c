// RUN: -m32 --termination --prune-const-writes
// RUN: -m64 --termination --prune-const-writes
// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <pthread.h>
#ifdef VEREDA_NATIVE
static unsigned __VERIFIER_nondet_uint(void) { return 4; }
static int __VERIFIER_nondet_int(void) { static unsigned n; return n++ % 2; }
#else
extern unsigned __VERIFIER_nondet_uint(void);
extern int __VERIFIER_nondet_int(void);
#endif
pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 1000) return 0;
  for (unsigned i = 0; i < n; ++i) {
    if (__VERIFIER_nondet_int()) {
      pthread_mutex_lock(&m);
      pthread_mutex_unlock(&m);
    } else if (pthread_mutex_trylock(&m) == 0) {
      pthread_mutex_unlock(&m);
    }
  }
  return 0;
}
