// RUN: -m32 --property-file %S/properties/unreach-call.prp --max-k-step 3
// RUN: -m64 --property-file %S/properties/unreach-call.prp --max-k-step 3
// EXPECT-NOT: Thread invariant excludes all error calls
// EXPECT: ^FALSE_REACH$
// A comparison with the old snapshot cannot constrain a later shared store.
#include "sc_posix_review.h"
#include <stdatomic.h>
static atomic_uint x;
static void *worker(void *p) {
  atomic_store(&x, 12);
  return 0;
}
int main(void) {
  pthread_t t;
  unsigned old = atomic_load(&x);
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  for (unsigned i = 0; i != 2; ++i)
    if (i && old < 7)
      A(atomic_load(&x) < 7);
  return 0;
}
