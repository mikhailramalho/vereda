// Summarised calls retain their distinct sites and their iteration values.
// RUN: --unwind 1 --witness - -m32 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: --unwind 1 --witness - -m64 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: ^\[INFO\] Summarised 1 array loop\(s\)$
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: type: "function_return"
// EXPECT-NOT: unwinding assertion
// EXPECT-NOT: no witness
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void reach_error(void);
unsigned long a[4];
int main(void) {
  for (unsigned long i = 0; i < 4; ++i) {
    a[i] = __VERIFIER_nondet_ulong();
    if (i == 2 && a[i] == 77)
      reach_error();
  }
  return 0;
}
