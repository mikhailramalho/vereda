// memcpy into a pointer that may be null fails, worded as ESBMC's check on
// the destination; the source, a local array, is never null.
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.null-pointer-dereference\.1\]  line 17  dereference failure: NULL pointer on DST$
// EXPECT-NOT: NULL pointer on SRC
// EXPECT: ^VERIFICATION FAILED$
#include <string.h>

extern int __VERIFIER_nondet_int(void);

int main(void) {
  char a[4], s[4] = {1, 2, 3, 4};
  char *p = a;
  if (__VERIFIER_nondet_int())
    p = 0;
  memcpy(p, s, 4);
  return a[0];
}
