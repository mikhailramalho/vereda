// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
extern unsigned long __VERIFIER_nondet_ulong(void);
extern long __VERIFIER_nondet_long(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);
volatile unsigned long unsigned_result;
volatile long signed_result;
int main(void) {
  unsigned long a = __VERIFIER_nondet_ulong();
  unsigned long b = __VERIFIER_nondet_ulong();
  unsigned long c = __VERIFIER_nondet_ulong(), r;
  __VERIFIER_assume(!(b < a));
  // The second link exists on only one incoming path.
  if (__VERIFIER_nondet_ulong()) __VERIFIER_assume(b <= c);
  if (__builtin_sub_overflow(c, a, &r)) reach_error();
  unsigned_result = r;
  long x = __VERIFIER_nondet_long();
  long y = __VERIFIER_nondet_long();
  long z = __VERIFIER_nondet_long(), s;
  __VERIFIER_assume(x < y);
  __VERIFIER_assume(y <= z);
  __VERIFIER_assume((unsigned long)x < (unsigned long)y);
  // A signed path alone cannot close the unsigned chain at z.
  if (__VERIFIER_nondet_ulong())
    __VERIFIER_assume((unsigned long)y <= (unsigned long)z);
  if (__builtin_sub_overflow(x, z, &s)) reach_error();
  signed_result = s;
  return 0;
}
