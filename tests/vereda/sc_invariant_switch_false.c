// RUN: --property-file %S/properties/unreach-call.prp --max-k-step 3
// EXPECT-NOT: Thread invariant excludes all error calls
// EXPECT: ^VERIFICATION FAILED$
#include "sc_posix_review.h"
volatile unsigned phase;
void *worker(void *p) {
  for (;;) {
    switch (phase) {
    case 0: phase = 1; break;
    case 1: phase = 2; break;
    case 2: reach_error(); break;
    default: phase = 0;
    }
  }
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
