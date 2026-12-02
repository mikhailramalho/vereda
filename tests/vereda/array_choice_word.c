// Word reads must recover every byte written on either branch.
// RUN: --ub-pointer-check=false --dump-smt-only
// RUN: --ub-pointer-check=false --dump-smt-only -m32
// RUN: --ub-pointer-check=false --dump-smt-only -DWIDTH=16
// RUN: --ub-pointer-check=false --dump-smt-only -DWIDTH=16 -m32
// RUN: --ub-pointer-check=false --dump-smt-only -DWIDTH=64
// RUN: --ub-pointer-check=false --dump-smt-only -DWIDTH=64 -m32
// RUN: --ub-pointer-check=false --dump-smt-only -DSMALL
// RUN: --ub-pointer-check=false --dump-smt-only -DSMALL -m32
// EXPECT: ^\(assert false\)\n\(check-sat\)
#ifndef WIDTH
#define WIDTH 32
#endif
#if WIDTH == 16
typedef unsigned short word;
extern word __VERIFIER_nondet_ushort(void);
#define VALUE __VERIFIER_nondet_ushort
#elif WIDTH == 64
typedef unsigned long long word;
extern word __VERIFIER_nondet_ulonglong(void);
#define VALUE __VERIFIER_nondet_ulonglong
#else
typedef unsigned word;
extern word __VERIFIER_nondet_uint(void);
#define VALUE __VERIFIER_nondet_uint
#endif
#ifdef SMALL
#define N 4
#else
#define N 1000
#endif
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
__attribute__((noinline)) void store_word(word *a, int i, word x) { a[i] = x; }
int main(void) {
  word a[N];
  int i = __VERIFIER_nondet_int(), g = __VERIFIER_nondet_int();
  word x = VALUE(), y = VALUE();
  __VERIFIER_assume(i >= 0 && i < N);
  if (g) store_word(a, i, x); else store_word(a, i, y);
#ifdef INVERT
  __VERIFIER_assert(a[i] != (g ? x : y));
#else
  __VERIFIER_assert(a[i] == (g ? x : y));
#endif
  return 0;
}
