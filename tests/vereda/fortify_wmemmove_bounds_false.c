// RUN: --unwind 12
// RUN: --unwind 12 -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure:.*(bounds|expired)
#include <assert.h>
#include <stddef.h>
#include <wchar.h>
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern wchar_t *__wmemmove_chk(wchar_t *, const wchar_t *, size_t, size_t);
int main(void) {
  wchar_t d[1] = {0}, s[3] = L"ab";
  size_t cap = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(cap >= 4 && cap <= 6);
  __wmemmove_chk(d, s, 3, cap);
}
