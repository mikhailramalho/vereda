// A bodyless fwrite returns at most nmemb, and 0 when nmemb is 0
// (C17 7.21.8.2). LLVM folds constant printf and fputs calls into it.
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stdio.h>
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
int main(void) {
  char b[4] = "abc";
  unsigned long k = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(k <= 3);
  size_t n = fwrite(b, 1, k, stdout);
  assert(n <= k);
  assert(k != 0 || n == 0);
  return 0;
}
