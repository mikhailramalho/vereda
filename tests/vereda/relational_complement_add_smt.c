// RUN: -m32 --unsigned-overflow-check --dump-smt-only
// RUN: -m64 --unsigned-overflow-check --dump-smt-only
// EXPECT: ^\(assert false\)\n\(check-sat\)
// EXPECT-NOT: bvuaddo
extern unsigned long __VERIFIER_nondet_ulong(void);
volatile unsigned long sink;
int main(void) {
  unsigned long a = __VERIFIER_nondet_ulong(), b = __VERIFIER_nondet_ulong();
  if (b <= ~a)
    sink = a + b;
}
