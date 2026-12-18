// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The safe twin of fold_branch_addend_false.c: k starts small.
extern int __VERIFIER_nondet_int(void);
extern _Bool __VERIFIER_nondet_bool(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  int k = __VERIFIER_nondet_int();
  _Bool flag = __VERIFIER_nondet_bool();
  if (!(n > 0 && n < 10) || k < 0 || k > 1000)
    return 0;
  for (int i = 0; i < n; i++) {
    if (flag)
      k += 4000;
    else
      k += 2000;
  }
  return 0;
}
