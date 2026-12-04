// RUN: -m64 --unwind 1 -DMODE=0
// RUN: -m32 --unwind 1 -DMODE=0
// RUN: -m64 --unwind 1 -DMODE=1
// RUN: -m32 --unwind 1 -DMODE=1
// RUN: -m64 --unwind 1 -DMODE=2
// RUN: -m32 --unwind 1 -DMODE=2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A summary index has a global bound even when LLVM keeps i64 arithmetic.
// Reading its table through a separate index preserves the value bounds.

extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
#ifndef MODE
#define MODE 0
#endif
int main(void) {
  unsigned long long values[4096];
  for (unsigned long long i = 0; i < 4096; ++i) {
#if MODE == 0
    values[i] = i * i;
#elif MODE == 1
    values[i] = i / (i % 7 + 1);
#else
    values[i] = i % (i % 7 + 1);
#endif
  }
  unsigned index = __VERIFIER_nondet_uint();
  __VERIFIER_assume(index < 4096);
#if MODE == 0
  __VERIFIER_assert(values[index] < (1ULL << 24));
#else
  __VERIFIER_assert(values[index] < (1ULL << 13));
#endif
}
