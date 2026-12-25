// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Both counters add one product, computed twice. y stays x + 3.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void) __attribute__((noreturn));
void reach_error(void) { __VERIFIER_error(); }
int main(void) {
  unsigned x = 0, y = 3;
  while (__VERIFIER_nondet_uint()) {
    unsigned a = __VERIFIER_nondet_uint(), b = __VERIFIER_nondet_uint();
    x += a * b;
    y += b * a;
  }
  if (x == 40 && y != 43)
    reach_error();
  return 0;
}
