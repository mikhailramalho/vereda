// Reading an index written on both paths selects only the stored values.
// RUN: --ub-pointer-check=false --dump-smt-only
// RUN: --ub-pointer-check=false --dump-smt-only -m32
// EXPECT: ^\(assert false\)\n\(check-sat\)
extern int __VERIFIER_nondet_int(void);
extern unsigned char __VERIFIER_nondet_uchar(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
__attribute__((noinline)) void write(unsigned char *a, int i, unsigned char x) { a[i] = x; }
int main(void) {
  unsigned char a[1000];
  int i = __VERIFIER_nondet_int(), g = __VERIFIER_nondet_int();
  unsigned char x = __VERIFIER_nondet_uchar(), y = __VERIFIER_nondet_uchar();
  __VERIFIER_assume(i >= 0 && i < 1000);
  if (g) write(a, i, x); else write(a, i, y);
#ifdef INVERT
  __VERIFIER_assert(a[i] != (g ? x : y));
#else
  __VERIFIER_assert(a[i] == (g ? x : y));
#endif
}
