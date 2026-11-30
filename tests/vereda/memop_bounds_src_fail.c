// memmove reading past its source fails, worded as memcpy's check, as in
// ESBMC; the destination is large enough.
// RUN: -m64 --multi-property
// RUN: -m32 --multi-property
// EXPECT: ^  FAILED       \[main\.memcpy-out-of-bounds\.1\]  line 16  dereference failure: memcpy length exceeds object bounds$
// EXPECT: ^VERIFICATION FAILED$
#include <string.h>

extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  char a[8], s[4] = {1, 2, 3, 4};
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 8)
    return 0;
  memmove(a, s, n);
  return a[0];
}
