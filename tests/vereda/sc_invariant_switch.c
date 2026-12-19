// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 3
// EXPECT: Thread invariant excludes all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include "sc_posix_review.h"
volatile unsigned phase;
void *worker(void *p) {
  for (;;) {
    phase = 1;
    switch (phase) {
    case 0: phase = 1; break;
    case 1: phase = 2; break;
    case 2: phase = 0; break;
    default: reach_error();
    }
#ifdef VEREDA_NATIVE
    return 0;
#endif
  }
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
