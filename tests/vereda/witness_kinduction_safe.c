// A k-induction proof under unreach-call writes a correctness witness: an
// invariant_set with a separately checked parity invariant over the source
// recurrence, kept even when LLVM folds its parity check.
// RUN: -m32 --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: Proved by k-induction
// EXPECT: entry_type: "invariant_set"
// EXPECT: specification: "CHECK\( init\(main\(\)\), LTL\(G ! call\(reach_error\(\)\)\) \)"
// EXPECT: data_model: "(ILP32|LP64)"
// EXPECT: type: loop_invariant
// EXPECT: value: .*x.*% 2ULL
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: violation_sequence
// EXPECT-NOT: no witness
extern unsigned __VERIFIER_nondet_uint(void);
extern void abort(void);
void reach_error(void) { abort(); }
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_uint()) {
    if (x % 2)
      reach_error();
    x += 2;
  }
  return 0;
}
