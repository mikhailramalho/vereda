// RUN: -m32 --unwind 3 -DFORM=0 --termination --prune-const-writes
// RUN: -m64 --unwind 3 -DFORM=0 --termination --prune-const-writes
// RUN: -m32 --unwind 3 -DFORM=1 --termination --prune-const-writes
// RUN: -m64 --unwind 3 -DFORM=1 --termination --prune-const-writes
// RUN: -m32 --unwind 3 -DFORM=2 --termination --prune-const-writes
// RUN: -m64 --unwind 3 -DFORM=2 --termination --prune-const-writes
// RUN: -m32 --unwind 3 -DFORM=3 --termination --prune-const-writes
// RUN: -m64 --unwind 3 -DFORM=3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: unsupported verifier assumption
// Unsupported proof-copy forms retain the ordinary-call fallback.
#if FORM == 0
extern void __VERIFIER_assume();
#elif FORM == 1
extern void __VERIFIER_assume(_Bool);
#elif FORM == 2
extern void __VERIFIER_assume(long);
#else
__attribute__((noinline, optnone)) void __VERIFIER_assume(int value) {
  (void)value;
}
#endif
int main(void) {
  __VERIFIER_assume(1);
  return 0;
}
