// RUN: -m32 --property-file %S/properties/unreach-call.prp --max-k-step 3
// RUN: -m64 --property-file %S/properties/unreach-call.prp --max-k-step 3
// EXPECT: ^FALSE_REACH$
#include "sc_posix_review.h"
volatile unsigned x, y;
static void *worker(void *p) {
  for (;;) {
    x++;
    y++;
    if (x > 1) y++;
    A(x == y);
#ifdef VEREDA_NATIVE
    if (x == 3) break;
#endif
  }
  return 0;
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  return 0;
}
