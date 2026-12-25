// RUN: -m32 --incremental-bmc --k-induction
// RUN: -m64 --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: array bounds violated
// The loop has no bound, and the sixth string lacks its zero: the base case
// goes on past the five reads before it and finds the overrun.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  for (unsigned i = 0; __VERIFIER_nondet_uint(); ++i) {
    unsigned size = __VERIFIER_nondet_uint() % 200 + 1;
    char *s = malloc(size);
    if (!s)
      return 0;
    memset(s, 'a', size);
    if (i != 5)
      s[size - 1] = 0;
    printf("%s\n", s);
    free(s);
  }
}
