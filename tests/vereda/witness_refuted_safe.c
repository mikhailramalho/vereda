// A refuted candidate must not escape in a successful proof's witness.
// RUN: -m32 --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: no witness
// EXPECT: Dropped loop invariant candidate
// EXPECT: type: loop_invariant
// EXPECT-NOT: value: .*x
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
void __VERIFIER_assert(int cond) { (void)cond; }
int main(void) {
  unsigned x = 0, s = 0;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(x < 3);
    ++x;
    if (s != 0)
      ++s;
    if (s != 0)
      reach_error();
  }
}
