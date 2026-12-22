// RUN: -m32 --k-induction --k-step 2 --max-k-step 10 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: -m64 --k-induction --k-step 2 --max-k-step 10 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT: invariant_set
// The base walk of kinduction_rebuild_safe is not retained; writing its
// correctness witness used to dereference the missing base state.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
extern void *malloc(__SIZE_TYPE__);
extern void free(void *);
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(x <= 6);
    x = x < 6 ? x + 1 : 6;
  }
  int *p = malloc(sizeof(int));
  if (p) {
    *p = (int)x;
    __VERIFIER_assert(*p <= 6);
    free(p);
  }
  return 0;
}
