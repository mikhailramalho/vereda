// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT-NOT: Finite loop state closure
// EXPECT: Loop invariant candidate @left .*@right in .* or
// EXPECT: Replaying candidate inputs from finite state closure
// EXPECT: Checking bound k = 1
// EXPECT: ^FALSE_REACH$
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

unsigned left, right, tick, mirror = 17;
static __attribute__((noinline)) void advance(void) {
  if (left == 1) {
    left = 2;
    right = 1;
  } else {
    left = 1;
    right = 2;
  }
  ++tick;
  if (left == 1) ++mirror;
}

int main(void) {
  for (;;) {
    if ((left == 1 && right != 2) || mirror != tick + 17)
      reach_error();
    // Comparing two fresh inputs leaves the replay underconstrained.
    // The symbolic fallback must still get the closure proposals.
    if (__VERIFIER_nondet_int() != __VERIFIER_nondet_int())
      advance();
  }
}
