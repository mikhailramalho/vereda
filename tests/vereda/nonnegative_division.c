// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The callees receive signed operands. Only their caller knows both sign
// bits are clear, so the results agree with unsigned division and remainder.
extern unsigned short __VERIFIER_nondet_ushort(void);
extern void __VERIFIER_assert(int);

static int quotient(int x, int y) { return x / y; }
static int remainder_of(int x, int y) { return x % y; }

int main(void) {
  unsigned short x = __VERIFIER_nondet_ushort();
  unsigned short d = __VERIFIER_nondet_ushort();
  if (!d)
    return 0;
  __VERIFIER_assert(quotient(x, d) == (unsigned)x / d);
  __VERIFIER_assert(remainder_of(x, d) == (unsigned)x % d);
  return 0;
}
