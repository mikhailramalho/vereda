// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Checking bound k = [2-9]
#include <pthread.h>
#include <assert.h>

extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);

static void *worker(void *unused) { return 0; }

int main(void) {
  pthread_t ids[3];
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n == 3);
  for (unsigned i = 0; i < n; ++i)
    pthread_create(&ids[i], 0, worker, 0);
  assert(0);
}
