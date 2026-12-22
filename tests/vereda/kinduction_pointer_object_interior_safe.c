// RUN: --k-induction -m32 --max-k-step 2 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// RUN: --k-induction -m64 --max-k-step 2 --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
// EXPECT: in pointer object set
// EXPECT-NOT: Dropped loop invariant candidate
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The two slots can both hold interior addresses of the same array.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int a[3], b;
int *slots[2] = {a + 1, a + 2};
int main(void) {
  int **p = slots + (__VERIFIER_nondet_uint() & 1u);
  *p = &b;
  for (;;) {
    unsigned i = __VERIFIER_nondet_uint() & 1u;
    *slots[i] = (*slots[i] + 1) % 5;
    if (*slots[i] >= 5) reach_error();
  }
}
