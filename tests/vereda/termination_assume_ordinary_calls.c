// RUN: -m32 --property termination --unwind 3 -DFORM=0
// RUN: -m64 --property termination --unwind 3 -DFORM=0
// RUN: -m32 --property termination --unwind 3 -DFORM=1
// RUN: -m64 --property termination --unwind 3 -DFORM=1
// RUN: -m32 --property termination --unwind 3 -DFORM=2
// RUN: -m64 --property termination --unwind 3 -DFORM=2
// RUN: -m32 --property termination --unwind 3 -DFORM=3
// RUN: -m64 --property termination --unwind 3 -DFORM=3
// EXPECT: ^TRUE$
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
