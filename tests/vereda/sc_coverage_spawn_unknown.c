// RUN: --property-file %S/properties/unreach-call.prp --unwind 1 --no-unwinding-assertions
// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 1 --multi-property
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: ^TRUE$
// The inner spawn is reachable even though the current ledger has no failure.
#include <pthread.h>
#include "../concurrency_native.h"

static int started;
static void *worker(void *arg) {
  if (started)
    return 0;
  started = 1;
  pthread_t child;
  pthread_create(&child, 0, worker, 0);
  pthread_join(child, 0);
  return 0;
}

int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  if (!started)
    reach_error();
}
