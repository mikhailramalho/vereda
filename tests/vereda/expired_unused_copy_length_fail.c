// RUN: --unwind 2
// EXPECT: accessed expired variable pointer `l'
// EXPECT: ^VERIFICATION FAILED$
// As expired_unused_copy_fail.c, with a length known only at run time.
#include <string.h>
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int *q, r;
  {
    int l = 1;
    q = &l;
  }
  int n = __VERIFIER_nondet_int();
  if (n < 0 || n > 4)
    return 0;
  memmove(&r, q, n);
  return 0;
}
