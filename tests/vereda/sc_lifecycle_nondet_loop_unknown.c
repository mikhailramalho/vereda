// RUN: --max-k-step 16 --property-file %S/properties/unreach-call.prp
// EXPECT: Thread invariant excludes all error calls
// EXPECT: ^TRUE$
#include <pthread.h>
#include "../concurrency_native.h"
// An unbounded worker leaves g in [0, 1] regardless of the number of iterations.
#ifdef VEREDA_NATIVE
static int native_choice(void) { static int n; return n++<2; }
#define __VERIFIER_nondet_int native_choice
#endif
int g;
void *worker(void *p) { while (__VERIFIER_nondet_int()) g=1; return 0; }
int main(void) {
  pthread_t id; pthread_create(&id,0,worker,0); pthread_join(id,0);
  if (g>1) reach_error(); return 0;
}
