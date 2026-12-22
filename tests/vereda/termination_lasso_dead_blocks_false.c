// RUN: -m32 --incremental-bmc --k-induction --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 4 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A CIL-style jump into if (0) leaves disconnected blocks after InstCombine.
// The prepared-IR audit must ignore their bare unreachable instructions.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  while (__VERIFIER_nondet_int()) {
    goto switch_default;
    if (0) {
switch_default:
      goto switch_break;
    } else {
switch_break:;
    }
  }
  return 0;
}
