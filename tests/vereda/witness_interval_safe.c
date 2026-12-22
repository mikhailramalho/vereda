// A checked interval names the source phi at the while keyword.
// RUN: -m32 --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: no witness
// EXPECT: format_version: "2.0"
// EXPECT: type: loop_invariant
// EXPECT: line: 18
// EXPECT: column: 3
// EXPECT: value: "\(s == 0ULL\)"
// EXPECT: format: c_expression
// EXPECT-NOT: inductive:
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned s = 0;
  while (__VERIFIER_nondet_uint()) {
    if (s != 0)
      ++s;
    if (s != 0)
      reach_error();
  }
}
