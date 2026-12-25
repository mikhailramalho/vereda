// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The inner loop keeps x - 2 * y whatever values it starts from.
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
        y += 2;
      }
    }
    x += 2;
    y += 1;
  }
  if (x == 8 && y % 128 != 4)
    reach_error();
  return 0;
}
