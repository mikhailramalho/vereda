// RUN: -m32 --incremental-bmc --k-induction
// RUN: -m64 --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Under k-induction the base case accepts a string read whose object ends in
// a zero byte, and proves the program once its loops are unrolled.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 3)
    return 0;
  for (unsigned i = 0; i <= n; ++i) {
    unsigned size = __VERIFIER_nondet_uint() % 200 + 1;
    char *s = malloc(size);
    if (!s)
      return 0;
    memset(s, 'a', size);
    s[size - 1] = 0;
    printf("%s\n", s);
    free(s);
  }
}
