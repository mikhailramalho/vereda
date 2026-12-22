// RUN: -m32 --unwind 1 -DFORM=0 --termination --prune-const-writes
// RUN: -m64 --unwind 1 -DFORM=0 --termination --prune-const-writes
// RUN: -m32 --unwind 1 -DFORM=1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 -DFORM=1 --termination --prune-const-writes
// RUN: -m32 --unwind 1 -DFORM=2 --termination --prune-const-writes
// RUN: -m64 --unwind 1 -DFORM=2 --termination --prune-const-writes
// RUN: -m32 --unwind 1 -DFORM=3 --termination --prune-const-writes
// RUN: -m64 --unwind 1 -DFORM=3 --termination --prune-const-writes
// RUN: -m32 --unwind 1 -DFORM=4 --termination --prune-const-writes
// RUN: -m64 --unwind 1 -DFORM=4 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Defined unsigned cycles: the three near-miss Boolean forms admit n=3,
// an odd bound is unreachable in steps of two, and a mutable memory bound
// cannot be replaced by its earlier assumed value.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
int main(void) {
#if FORM == 4
  volatile unsigned bound = 2;
  unsigned n = bound;
  __VERIFIER_assume((n & 1u) == 0);
  for (unsigned i = 0; i != bound; i += 2)
    bound = 1;
#else
  unsigned n = __VERIFIER_nondet_uint();
#if FORM == 3
  __VERIFIER_assume(n == 1);
#else
  __VERIFIER_assume(n == 3);
#if FORM == 0
  __VERIFIER_assume(n ^ 1u);
#elif FORM == 1
  __VERIFIER_assume((n & 3u) ^ 1u);
#else
  __VERIFIER_assume((n & 1u) ^ 2u);
#endif
#endif
  volatile unsigned cell = 0;
  for (unsigned i = 0; i != n; i += 2)
    cell = i;
#endif
  return 0;
}
