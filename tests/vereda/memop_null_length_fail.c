// As memop_null_zero_length, but the length is 3 where the pointer is
// null: memset fails, worded as ESBMC's check for memset (no operand name).
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.null-pointer-dereference\.1\]  line 19  dereference failure: NULL pointer$
// EXPECT: ^VERIFICATION FAILED$
#include <string.h>

extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  char a[4] = {0};
  int c = __VERIFIER_nondet_int();
  char *p = c ? 0 : a;
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 4 || (c && n != 3))
    return 0;
  memset(p, 7, n);
  return a[0];
}
