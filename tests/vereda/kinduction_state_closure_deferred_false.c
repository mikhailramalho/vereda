// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: Replaying candidate inputs from finite state closure
// EXPECT-NOT: Candidate input replay diverged
// EXPECT-NOT: Checking bound k = 1
// EXPECT: ^FALSE_REACH$
// Several exact values share the region below 49. Dropping the deferred
// states instead of resuming them would miss the seventh iteration.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
unsigned x, square;
static __attribute__((noinline)) void advance(void) {
  ++x;
  square = x * x;
}
int main(void) {
  while (__VERIFIER_nondet_int()) {
    advance();
    if (square == 49) reach_error();
  }
  return 0;
}
