// RUN: -m32 --property unreach-call --max-k-step 2
// RUN: -m64 --property unreach-call --max-k-step 2
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: Thread invariant excludes
#include "sc_posix_review.h"
__asm__(".globl foo");
volatile unsigned x, y;
static void *worker(void *p) {
  for (;;) {
    x++;
    y++;
    A(x == y);
  }
}
int main(void) {
  pthread_t t;
  pthread_create(&t, 0, worker, 0);
  pthread_join(t, 0);
  return 0;
}
