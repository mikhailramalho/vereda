// RUN: --unwind 12
// RUN: --unwind 12 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stddef.h>
#include <wchar.h>
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern wchar_t *__wmemset_chk(wchar_t *, wchar_t, size_t, size_t);
int main(void) {
  wchar_t d[6] = {0}, s[3] = L"ab";
  size_t cap = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(cap >= 3 && cap <= 6);
  assert(__wmemset_chk(d, L'x', 3,  cap) == d);
  assert(d[0] == L'x' && d[2] == L'x' && d[3] == 0);
}
