// RUN: --incremental-bmc --max-k-step 2 --no-summarize-array-loops
// EXPECT: Resuming main
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
volatile unsigned prefix;
int main(void) {
  unsigned left = 0, right = 0;
  do {
    ++prefix;
    if (prefix == 3)
      break;
    if (__VERIFIER_nondet_uint())
      ++left;
    else
      ++right;
  } while (__VERIFIER_nondet_uint());
  __VERIFIER_assert(prefix >= 1 && prefix <= 3);
  __VERIFIER_assert(left + right == (prefix < 3 ? prefix : 2));
}
