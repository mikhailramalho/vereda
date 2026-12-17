// RUN: -m32 --unwind 1 --dump-smt-only
// RUN: -m64 --unwind 1 --dump-smt-only
// EXPECT: ^\(assert false\)\n\(check-sat\)
// EXPECT-NOT: bvuaddo
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assert(int);
volatile unsigned long sink;
int main(void) {
  unsigned long a = __VERIFIER_nondet_ulong(), b = __VERIFIER_nondet_ulong(), r;
  if (a <= ~b) {
    int overflow = __builtin_add_overflow(a, b, &r);
    sink = r;
    __VERIFIER_assert(!overflow);
  } else {
    int overflow = __builtin_add_overflow(b, a, &r);
    sink = r;
    __VERIFIER_assert(overflow);
  }
}
