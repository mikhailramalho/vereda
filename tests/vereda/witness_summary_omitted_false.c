// An unrepresentable signed result drops its waypoint, not the summary.
// RUN: --unwind 1 --witness - -m32 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: --unwind 1 --witness - -m64 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: ^\[INFO\] Summarised 1 array loop\(s\)$
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: omitting witness waypoint at .*\(__VERIFIER_nondet_unknown\): cannot represent call result
// EXPECT: type: "target"
// EXPECT-NOT: type: "function_return"
// EXPECT-NOT: unwinding assertion
// EXPECT-NOT: no witness
extern long __VERIFIER_nondet_unknown(void);
extern void reach_error(void);
long a[4];
int main(void) {
  for (unsigned long i = 0; i < 4; ++i)
    a[i] = __VERIFIER_nondet_unknown();
  if (a[0] == -1 && a[1] == -1 && a[2] == -1 && a[3] == -1)
    reach_error();
  return 0;
}
