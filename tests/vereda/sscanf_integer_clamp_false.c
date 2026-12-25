// RUN: -m32
// EXPECT: ^VERIFICATION FAILED$
// On ILP32 the octal magnitude exceeds LONG_MAX before conversion to char.
#include <assert.h>
#include <stdio.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  char src[] = "                                 0074270033045";
  src[0] = __VERIFIER_nondet_int() ? ' ' : '\t';
  signed char x;
  if (sscanf(src, "%hhi", &x) == 1)
    assert(x == 37);
}
