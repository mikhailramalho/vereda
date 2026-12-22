// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT-NOT: Finite loop state closure
// EXPECT: Replaying candidate inputs from finite state closure
// EXPECT-NOT: Checking bound k = 1
// EXPECT: ^FALSE_REACH$
// Replay the complete prefix across two switch cases sharing a successor.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned tick, mirror;
static __attribute__((noinline)) int advance(void) {
  ++tick;
  mirror = tick * tick;
  return tick == 257 && mirror == 66049;
}
int main(void) {
  for (;;) {
    unsigned n = __VERIFIER_nondet_uint();
    switch (n) {
    case 1: case 2:
      if (advance()) reach_error();
      break;
    default: return 0;
    }
  }
}
