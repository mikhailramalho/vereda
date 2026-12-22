// RUN: -m32 --unwind 3 -DFORM=0 --termination --prune-const-writes
// RUN: -m64 --unwind 3 -DFORM=0 --termination --prune-const-writes
// RUN: -m32 --unwind 3 -DFORM=1 --termination --prune-const-writes
// RUN: -m64 --unwind 3 -DFORM=1 --termination --prune-const-writes
// RUN: -m32 --unwind 3 -DFORM=2 --termination --prune-const-writes
// RUN: -m64 --unwind 3 -DFORM=2 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// Each form admits n = 3. Calls with equal inputs can make distinct
// choices, a returning arm can bypass an assumption, and parity alone
// cannot make a bound reachable in steps of four.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
static unsigned choose(void) { return __VERIFIER_nondet_uint() & 1u; }
static unsigned bit(void) { return choose(); }
static void restrict_bound(unsigned n) {
#if FORM == 0
  __VERIFIER_assume((n & 3u) == 1u + 2u * (bit() ^ bit()));
#elif FORM == 1
  if (bit())
    return;
  __VERIFIER_assume((n & 3u) == 1);
#else
  __VERIFIER_assume((n & 1u) == 1);
#endif
}
static unsigned advance(unsigned i) { return i + 4; }
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  restrict_bound(n);
  for (unsigned i = 5; i != n; i = advance(i))
    ;
  return 0;
}
