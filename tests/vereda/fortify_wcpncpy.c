// RUN: --unwind 12
// RUN: --unwind 12 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stddef.h>
#include <wchar.h>
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern wchar_t *__wcpncpy_chk(wchar_t *, const wchar_t *, size_t, size_t);
int main(void) {
  wchar_t d[6] = L"xxxx", s[3] = L"ab";
  size_t cap = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(cap >= 3 && cap <= 6);
  assert(__wcpncpy_chk(d, s, 3, cap) == d + 2);
  assert(d[0] == L'a' && d[1] == L'b' && d[2] == 0 && d[3] == L'x');
}
