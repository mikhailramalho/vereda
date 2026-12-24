// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: Inductive step FP abstraction SAT; solving exact step
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^TRUE$
// EXPECT-NOT: before exact inductive solving
// EXPECT-NOT: ^FALSE_REACH$
// Floating-point abstraction refinement must not advance BMC to a deeper
// bound first, since unrolling exact IEEE-754 arithmetic across multiple
// iterations in BMC is much heavier than solving one exact k=1 step.
// Ranges cannot tell that w and y + y are the same value.
extern int __VERIFIER_nondet_int(void);
extern double __VERIFIER_nondet_double(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);

int main(void) {
  double s = 1.0;
  while (__VERIFIER_nondet_int()) {
    double y = __VERIFIER_nondet_double();
    __VERIFIER_assume(y >= 1.0 && y <= 2.0);
    s = (s * y * y) / (y + s);
    double w = y * 2.0;
    if (w != y + y && s != 12345.0)
      reach_error();
  }
}
