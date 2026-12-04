// RUN: --unwind 12
// RUN: --unwind 12 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stddef.h>
#include <wchar.h>
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern wchar_t *__wcsncat_chk(wchar_t *, const wchar_t *, size_t, size_t);
int main(void) {
  wchar_t d[6] = L"q", s[3] = L"ab";
  size_t cap = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(cap >= 4 && cap <= 6);
  assert(__wcsncat_chk(d, s, 2, cap) == d);
  assert(d[0] == L'q' && d[1] == L'a' && d[2] == L'b' && d[3] == 0);
}
