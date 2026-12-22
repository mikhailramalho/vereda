// A witness request must retain the nondeterministic array summary.
// RUN: --unwind 1 --witness - -m32 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: --unwind 1 --witness - -m64 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: ^\[INFO\] Summarised 1 array loop\(s\)$
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: unwinding assertion
// EXPECT-NOT: no witness
extern long __VERIFIER_nondet_long(void);
extern void reach_error(void);
long a[4];
int main(void) {
  for (unsigned long i = 0; i < 4; ++i)
    a[i] = __VERIFIER_nondet_long() & 255;
  if (a[0] < 0 || a[3] > 255)
    reach_error();
  return 0;
}
