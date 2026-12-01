// memcmp compares all n bytes (C17 7.24.4.1), so a length past the shorter
// object fails even where the bytes differ earlier, worded as ESBMC's
// check; lengths up to it pass.
// RUN: -m64
// RUN: -m32
// EXPECT: ^  FAILED       \[main\.memcmp-out-of-bounds\.1\]  line 17  dereference failure: memcmp length exceeds object bounds$
// EXPECT: ^VERIFICATION FAILED$
#include <string.h>

extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  char a[8] = "abcdefg", b[4] = "xyz";
  unsigned n = __VERIFIER_nondet_uint();
  if (n > 5)
    return 0;
  return memcmp(a, b, n) < 0;
}
