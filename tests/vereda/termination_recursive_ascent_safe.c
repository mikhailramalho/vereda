// RUN: -m32 -DCASE=0 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 -DCASE=0 --max-k-step 2 --termination --prune-const-writes
// RUN: -m32 -DCASE=1 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 -DCASE=1 --max-k-step 2 --termination --prune-const-writes
// RUN: -m32 -DCASE=2 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 -DCASE=2 --max-k-step 2 --termination --prune-const-writes
// RUN: -m32 -DCASE=3 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 -DCASE=3 --max-k-step 2 --termination --prune-const-writes
// RUN: -m32 -DCASE=4 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 -DCASE=4 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Argument descent bounds recursion
extern unsigned long __VERIFIER_nondet_ulong(void);
#if CASE == 3
__attribute__((noinline)) unsigned long f(unsigned long i, unsigned long n) {
  if (i < n) return f(i + 1, n) + f(i + 1, n);
  return 0;
}
#else
unsigned long f(unsigned long n);
#if CASE == 2
__attribute__((noinline)) unsigned long g(unsigned long n) {
  if (n < 1000UL) return f(n + 2);
  return 0;
}
#endif
__attribute__((noinline)) unsigned long f(unsigned long n) {
#if CASE == 0
  if (n < 1000UL) return f(n + 1) + f(n + 2);
#elif CASE == 1
  if (n < ~0UL) return f(n + 1) + f(n + 1);
#elif CASE == 2
  if (n < 1000UL) return g(n) + g(n + 1);
#else
  const unsigned long step = (1UL << (sizeof(long) * 8 - 1)) + 1UL;
  if (n <= ~0UL - step) return f(n + step) + f(n + step);
#endif
  return 0;
}
#endif
int main(void) {
#if CASE == 3
  return (int)f(__VERIFIER_nondet_ulong(), __VERIFIER_nondet_ulong());
#else
  return (int)f(__VERIFIER_nondet_ulong());
#endif
}
// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
