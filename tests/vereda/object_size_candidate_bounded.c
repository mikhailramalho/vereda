// RUN: --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: candidate %[ij][.0-9]* in \[0,8\)
// Both counters reach A's size at their headers on the last test, where a
// size bound would be wrong. The intervals bound them already, so no size
// candidate is proposed for them.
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
