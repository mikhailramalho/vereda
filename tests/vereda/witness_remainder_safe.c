// RUN: -m32 --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: -m32 -DTYPE=int --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: -m64 -DTYPE=int --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: value: .* % 3ULL
// EXPECT-NOT: value: "\(i == 0
// A postcondition needs a remainder candidate. Its witness must allow 3 and 6.
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
#ifndef TYPE
#define TYPE unsigned
#endif
int main(void) {
  TYPE i = 0;
  while (i < 100) {
    if (__VERIFIER_nondet_int())
      i += 3;
    else
      i += 6;
  }
  if (i % 3 != 0)
    reach_error();
  return 0;
}
