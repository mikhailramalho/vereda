// A bounded wide copy need not write a terminator.
// RUN: --unwind 6
// EXPECT: ^VERIFICATION FAILED$
#include <wchar.h>

extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

int main(void) {
  wchar_t src[] = {0x1234, __VERIFIER_nondet_uint() & 1 ? 0x3456 : 0, 0};
  wchar_t dst[] = {7, 7, 7};
  wcsncpy(dst, src, 2);
  __VERIFIER_assert(dst[1] == 0);
}
