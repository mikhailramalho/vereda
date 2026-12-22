// RUN: -m32 --unwind 1 -DFORM=0 --termination --prune-const-writes
// RUN: -m64 --unwind 1 -DFORM=0 --termination --prune-const-writes
// RUN: -m32 --unwind 1 -DFORM=1 --termination --prune-const-writes
// RUN: -m64 --unwind 1 -DFORM=1 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
#if FORM == 1
static unsigned long descend(unsigned long n);
static unsigned long forward(unsigned long n) { return descend(n); }
static unsigned long descend(unsigned long n) { return forward(n); }
#else
static unsigned long descend(unsigned long n) {
  if (n != 0)
    return descend(n - 2);
  return 0;
}
#endif
int main(void) { return (int)descend(3); }
