// From #1752
// The second read is one past b at the sentinel. The first test skips it.
// RUN: -m32 --max-k-step 1
// RUN: -m64 --max-k-step 1
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[main.assertion.[0-9]+\].*__VERIFIER_assert
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int a[] = {1, 2, 3, 4, 0};
  int c[] = {1, 2, 3, 7, 0};
  int b[] = {1, 2, 3, 4};
  int choose = __VERIFIER_nondet_int();
  int *start = choose ? a : c;
  int *p = start;
  int i = 0;
  while (*p && *p == b[i]) {
    ++p;
    ++i;
  }
  __VERIFIER_assert(i == 4 && p == start + i);
}

// Vereda: unmet EXPECT: ^VERIFICATION FAILED$
// MODE: FUTURE
// Vereda: verdict UNKNOWN
