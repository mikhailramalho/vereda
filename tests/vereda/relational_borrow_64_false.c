// RUN: -m64 --unsigned-overflow-check 
// EXPECT: ^VERIFICATION FAILED$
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
int main(void) {
  unsigned long a = __VERIFIER_nondet_ulong(), b = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(a < b);
  __VERIFIER_assert(a <= b);
  result = a - b;
}
