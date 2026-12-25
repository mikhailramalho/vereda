// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
// One counter differs on the subtraction path.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void) __attribute__((noreturn));
void reach_error(void) { __VERIFIER_error(); }
int main(void) {
  unsigned s = __VERIFIER_nondet_uint();
  unsigned a = 0, b = s, c = 3, d = s + 7;
  while (__VERIFIER_nondet_uint()) {
    unsigned step = __VERIFIER_nondet_uint();
    if (__VERIFIER_nondet_uint()) {
      a += step; b += step; c += step; d += step;
    } else {
      a -= 2; b -= 2; c -= 2; d -= 3;
    }
  }
  if (b - a != s || c - b != 3 - s || d - c != s + 4 || d - b != 7)
    reach_error();
  return 0;
}
