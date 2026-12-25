// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
// One path of the inner loop adds one too many to y.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void) __attribute__((noreturn));
void reach_error(void) { __VERIFIER_error(); }
int main(void) {
  unsigned char x = 0, y = 0;
  while (__VERIFIER_nondet_uint()) {
    while (__VERIFIER_nondet_uint()) {
      if (__VERIFIER_nondet_uint()) {
        x += 2;
        y += 1;
      } else {
        x += 4;
        y += 3;
      }
    }
    x += 2;
    y += 1;
  }
  if (x == 8 && y % 128 != 4)
    reach_error();
  return 0;
}
