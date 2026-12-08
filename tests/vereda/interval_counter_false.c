// RUN: -m32 --k-induction --max-k-step 16
// RUN: -m64 --k-induction --max-k-step 16
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// As interval_counter_safe.c with a short loop whose last iterations set st.
extern void __VERIFIER_assert(int);
int size = 10;
int main(void) {
  int a = 0, c = 0, st = 0;
  while (c < size) {
    if (c > 7)
      st = 1;
    if (c < size && st == 1)
      a = 1;
    c++;
  }
  __VERIFIER_assert(a == 0);
}
