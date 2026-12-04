// RUN: --unwind 12
// RUN: --unwind 12 -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure:.*bounds
#include <stddef.h>
#include <wchar.h>
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern wchar_t *__wcsncat_chk(wchar_t *, const wchar_t *, size_t, size_t);
int main(void) {
  wchar_t d[1] = {0}, s[4] = L"abc";
  size_t cap = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(cap == 2);
  // The second copied character is outside d before the supplied bound
  // would abort on the third character.
  __wcsncat_chk(d, s, 3, cap);
}
