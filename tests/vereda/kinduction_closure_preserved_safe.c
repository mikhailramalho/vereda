// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: Finite loop state closure
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_REACH$
// Correlated control fields coexist with arithmetic state; partial closure
// proposals must be checked without weakening the real reach-error property.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

unsigned left, right, tick, mirror = 17;
static __attribute__((noinline)) void advance(void) {
  if (left == 5) {
    left = 7;
    right = 9;
  } else {
    left = 5;
    right = 11;
  }
  ++tick;
  ++mirror;
}

int main(void) {
  while (__VERIFIER_nondet_int()) {
    if ((left == 5 && right != 11) || mirror != tick + 17)
      reach_error();
    advance();
  }
}
