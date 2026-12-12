// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp --dump-smt-too
// RUN: -m64 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp --dump-smt-too
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: \(select\b
// When the low byte of a product is the array default, a reload should
// recover the same conditional word as the source expression.
extern unsigned long __VERIFIER_nondet_ulong(void);
static int failed;
void reach_error(void) { failed = 1; }
volatile unsigned long result;

void update(unsigned long a, unsigned long b, int choose) {
  if (choose)
    result = a * b;
  else
    result = a + b;
}

int main(void) {
  unsigned long a = __VERIFIER_nondet_ulong();
  unsigned long b = __VERIFIER_nondet_ulong();
  int choose = a < b;
  update(a, b, choose);
  if (result != (choose ? a * b : a + b))
    reach_error();
  return failed;
}
