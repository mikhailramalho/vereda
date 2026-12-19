// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT-NOT: Thread invariant excludes all error calls
// EXPECT: ^VERIFICATION FAILED$
#include "sc_posix_review.h"
unsigned count;
void *worker(void *p) {
  for (;;) {
    ++count;
    A(count != 3);
  }
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
}
