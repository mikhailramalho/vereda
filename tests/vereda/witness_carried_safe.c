// RUN: -m32 --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: value: "!\(.*n.*unsigned long long\)k.*unsigned long long\)j
// The first counter is overwritten. Its final value can still be
// eliminated using the checked relation with k and n.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n > 1000000)
    return 0;
  int k = n, i = 0;
  while (i < n) {
    --k;
    i += 2;
  }
  i = 7;
  int j = 0;
  while (j < n / 2) {
    if (k <= 0 || i != 7)
      reach_error();
    --k;
    ++j;
  }
  return 0;
}
