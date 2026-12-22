// RUN: -m32 --unwind 3 --termination --prune-const-writes
// RUN: -m64 --unwind 3 --termination --prune-const-writes
// RUN: -m32 --unwind 3 -DFORCE_ODD --termination --prune-const-writes
// RUN: -m64 --unwind 3 -DFORCE_ODD --termination --prune-const-writes
// RUN: -m32 --unwind 3 -DFORCE_ODD -DNO_STORE --termination --prune-const-writes
// RUN: -m64 --unwind 3 -DFORCE_ODD -DNO_STORE --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Termination must not be inferred from LLVM's null-store UB reasoning.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
#ifdef FORCE_ODD
  __VERIFIER_assume(n == 1);
#else
  __VERIFIER_assume(n <= 100);
#endif
#ifndef NO_STORE
  if (n & 1)
    *(unsigned *)0 = 0;
#endif
  for (unsigned i = 0; i != n; i += 2) {}
}
