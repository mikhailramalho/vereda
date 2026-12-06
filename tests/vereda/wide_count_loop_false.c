// RUN: --unwind 2
// RUN: --unwind 2 -m32
// RUN: --unwind 2 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: memcpy length exceeds object bounds
#include <stddef.h>
#include <stdint.h>
#include <wchar.h>
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
int main(void) {
  wchar_t d[8] = {0}, s[8] = {0};
  size_t n = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(n == SIZE_MAX / sizeof(wchar_t) + 1);
  for (unsigned i = 0; i < 8; ++i)
    wmemcpy(d + i, s + i, n);
}
