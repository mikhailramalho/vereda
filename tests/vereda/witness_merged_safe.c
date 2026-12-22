// RUN: -m32 --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: value: "!\(.*n.*unsigned long long\)k.*unsigned long long\)j
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 0 || n > 1000000) return 0;
  int k = n, i = 0, h = 0;
  while (i < n) {
    if (__VERIFIER_nondet_int()) break;
    --k;
    i += 2;
    h += 3;
    if (3 * i != 2 * h) reach_error();
  }
  i = 7;
  h = 9;
  int j = 0;
  while (j < n / 2) {
    if (k <= 0 || i != 7 || h != 9) reach_error();
    --k;
    ++j;
  }
  return 0;
}
