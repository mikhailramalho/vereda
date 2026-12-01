// memcpy of one byte more than a heap object holds fails; the lengths up
// to its size pass (the length is nondet, at most size + 1).
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.memcpy-out-of-bounds\.1\]  line 20  dereference failure: memcpy length exceeds object bounds$
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
#include <string.h>

extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  char s[16] = "abcdefghijklmno";
  unsigned size = __VERIFIER_nondet_uint(), n = __VERIFIER_nondet_uint();
  if (size < 1 || size > 15 || n > size + 1)
    return 0;
  char *p = malloc(size);
  if (!p)
    return 0;
  memcpy(p, s, n);
  free(p);
  return 0;
}
