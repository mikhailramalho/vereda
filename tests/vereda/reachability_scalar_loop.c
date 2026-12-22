// RUN: --incremental-bmc --max-k-step 3 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT-NOT: Invariant global loads exclude
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
int phase;
int main(void) {
  while (__VERIFIER_nondet_int()) {
    if (phase != 0)
      reach_error();
    phase = 1;
  }
}
