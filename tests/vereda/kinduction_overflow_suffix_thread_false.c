// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 1
// EXPECT: ^FALSE_OVERFLOW$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The worker can still observe an invalid shift.

extern unsigned __VERIFIER_nondet_uint(void);
static volatile unsigned saved;

__attribute__((noinline)) static unsigned bit(unsigned n) {
  return 1u << n;
}

#include <pthread.h>

static void *worker(void *arg) {
  saved = bit(*(unsigned *)arg);
  return 0;
}

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n < 32)
    saved = bit(n);
  if (n == 33) {
    pthread_t t;
    pthread_create(&t, 0, worker, &n);
    pthread_join(t, 0);
  }
  for (unsigned i = 0; i < n; ++i)
    saved += i;
  return 0;
}
