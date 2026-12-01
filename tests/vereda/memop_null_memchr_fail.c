// memchr on a pointer that may be null, with a length of at least 1, fails,
// worded as ESBMC's check on memchr. Its model's loop, run for a nondet length,
// checks its reads too, and that check sorts first at the line.
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.null-pointer-dereference\.\d\]  line 19  dereference failure: NULL pointer on memchr$
// EXPECT: ^VERIFICATION FAILED$
#include <string.h>

extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  char a[4] = {1, 2, 3, 4};
  char *p = __VERIFIER_nondet_int() ? a : 0;
  unsigned n = __VERIFIER_nondet_uint();
  if (n < 1 || n > 4)
    return 0;
  return memchr(p, 3, n) != 0;
}
