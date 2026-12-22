// Summarised calls retain their distinct sites and their iteration values.
// RUN: --unwind 1 --witness - -m32 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: --unwind 1 --witness - -m64 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: ^\[INFO\] Summarised 1 array loop\(s\)$
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: value: "\\\\result == 11"[\s\S]*value: "\\\\result == 22"[\s\S]*value: "\\\\result == 33"
// EXPECT-NOT: unwinding assertion
// EXPECT-NOT: no witness
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void reach_error(void);
unsigned long a[6];
int main(void) {
  for (unsigned long i = 0; i < 6; ++i)
    a[i] = i % 2 ? __VERIFIER_nondet_ulong() : 0;
  if (a[0] == 0 && a[1] == 11 && a[2] == 0 && a[3] == 22 && a[4] == 0 && a[5] == 33)
    reach_error();
  return 0;
}
