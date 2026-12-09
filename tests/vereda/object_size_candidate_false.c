// RUN: --k-induction --max-k-step 12
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// As object_size_candidate_safe.c, but the search can end on the last
// element: the size bound holds, the assertion does not.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int A[8];
  int i;
  for (i = 0; i < 7; i++)
    A[i] = __VERIFIER_nondet_int();
  A[7] = 0;
  for (i = 0; A[i] != 0; i++) {
  }
  __VERIFIER_assert(i < 7);
  return 0;
}
