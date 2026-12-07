// RUN: -m32 --unsigned-overflow-check --dump-smt-only
// EXPECT: ^\(assert false\)\n\(check-sat\)
extern unsigned long __VERIFIER_nondet_ulong(void);
extern long __VERIFIER_nondet_long(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
volatile unsigned long result;
static void unsigned_order(unsigned long a, unsigned long b) {
  __VERIFIER_assume(a < b);
  __VERIFIER_assert(a <= b);
  result = b - a;
}
static void signed_order(long a, long b) {
  __VERIFIER_assume(a < b);
  __VERIFIER_assert(a <= b);
}
int main(void) {
  unsigned_order(__VERIFIER_nondet_ulong(), __VERIFIER_nondet_ulong());
  signed_order(__VERIFIER_nondet_long(), __VERIFIER_nondet_long());
}
