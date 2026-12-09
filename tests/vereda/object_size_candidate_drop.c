// RUN: --k-induction --max-k-step 5
// EXPECT: Dropped loop invariant candidate %j[.0-9]* in \[0,8\)
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The first loop's counter reaches A's size at its header on the last test,
// so the size candidate is wrong and the step drops it; the intervals still
// prove the program.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int A[8];
  int s = 0, i = 0;
  for (int j = 0; j < 8; j++)
    A[j] = __VERIFIER_nondet_int();
  while (i < 8) {
    s += A[i];
    i++;
  }
  __VERIFIER_assert(i == 8);
  return s * 0;
}
