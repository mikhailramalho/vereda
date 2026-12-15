// RUN: -m32 --unwind 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --unwind 1 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void reach_error(void);
volatile unsigned long sink;
int main(void) {
  unsigned long a = __VERIFIER_nondet_ulong();
  unsigned long b = __VERIFIER_nondet_ulong(), r;
  if (a <= ~b) {
    int carry = __builtin_add_overflow(a, b, &r);
    sink = r;
    if (carry) reach_error();
  }
  return 0;
}
