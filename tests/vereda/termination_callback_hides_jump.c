// RUN: --property-file %S/properties/termination.prp
// EXPECT: ^VERIFICATION UNKNOWN: non-local jump
// EXPECT-NOT: ^TRUE$
// No run reaches outside, but the jump that follows it must still be refused.
#include <ucontext.h>
extern void outside(void (*f)(void));

static void forever(void) {
  for (;;)
    ;
}

int main(void) {
  volatile int never = 0;
  if (never == 1 && never == 2)
    outside(forever);
  ucontext_t here;
  getcontext(&here);
  setcontext(&here);
  return 0;
}
