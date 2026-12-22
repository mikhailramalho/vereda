// RUN: -m32 --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: loop_invariant
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n > 1000000) return 0;
  int k = n, i = 0;
  while (i < n) {
    if (__VERIFIER_nondet_int()) break;
    --k;
    i += 2;
  }
  i = 7;
  int j = 0;
  while (j < n / 2) {
    if (k <= 1 || i != 7) reach_error();
    --k;
    ++j;
  }
  return 0;
}
