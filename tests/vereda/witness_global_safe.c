// A scalar memory candidate in a reachable callee names its global.
// Exercise induction separately from the scalar reachability proof.
// RUN: -m32 --k-induction --max-k-step 4 --witness - --multi-property --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 4 --witness - --multi-property --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: no witness
// EXPECT: value: "\(s == 0ULL\)"
// EXPECT: function: "count"
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static unsigned s;
static void count(void) {
  while (__VERIFIER_nondet_uint()) {
    if (s != 0)
      ++s;
    if (s != 0)
      reach_error();
  }
}
int main(void) { count(); }
