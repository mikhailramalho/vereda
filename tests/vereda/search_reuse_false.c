// From #1752
// The second call must read the modified array and use the new target.
// RUN: -m32 --max-k-step 1
// RUN: -m64 --max-k-step 1
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[main.assertion.[0-9]+\].*__VERIFIER_assert
extern void __VERIFIER_assert(int);

__attribute__((noinline)) static int find(int *a, int x) {
  int i = 0;
  while (a[i] != x && a[i] != 0)
    ++i;
  return i;
}

int main(void) {
  int a[] = {1, 2, 3, 4, 5, 0};
  int first = find(a, 4);
  a[4] = 6;
  int second = find(a, 6);
  __VERIFIER_assert(first == 3 && second == 5);
}

// Vereda: unmet EXPECT: ^VERIFICATION FAILED$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
