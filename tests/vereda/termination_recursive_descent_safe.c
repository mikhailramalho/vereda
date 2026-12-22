// RUN: -m32 --unwind 1 -DFORM=0 --termination --prune-const-writes
// RUN: -m64 --unwind 1 -DFORM=0 --termination --prune-const-writes
// RUN: -m32 --unwind 1 -DFORM=1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 -DFORM=1 --termination --prune-const-writes
// RUN: -m32 --unwind 1 -DFORM=2 --termination --prune-const-writes
// RUN: -m64 --unwind 1 -DFORM=2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^Argument descent bounds recursion and every remaining loop is finite$
// EXPECT-NOT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
extern unsigned long __VERIFIER_nondet_ulong(void);

#if FORM == 1
static unsigned long descend(unsigned long n);
static unsigned long forward(unsigned long n) {
  if (n != 0)
    return descend(n);
  return 0;
}
static unsigned long descend(unsigned long n) {
  if (n != 0)
    return forward(n - 1) + 1;
  return 0;
}
#else
static unsigned long descend(unsigned long n) {
#if FORM == 2
  if (n >= 2)
    return descend(n - 1) + descend(n - 2);
#else
  if (n != 0)
    return descend(n - 1) * 3 + 1;
#endif
  return 0;
}
#endif

int main(void) {
  return (int)descend(__VERIFIER_nondet_ulong());
}
// Vereda: unmet EXPECT: ^TRUE$
// MODE: FUTURE
// Vereda: verdict FAILED
