// RUN: --unwind 8
// RUN: --unwind 8 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stddef.h>
#include <wchar.h>
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern char *__strncpy_chk(char *, const char *, size_t, size_t);
extern char *__stpncpy_chk(char *, const char *, size_t, size_t);
extern char *__strncat_chk(char *, const char *, size_t, size_t);
extern wchar_t *__wmemcpy_chk(wchar_t *, const wchar_t *, size_t, size_t);
extern wchar_t *__wmemmove_chk(wchar_t *, const wchar_t *, size_t, size_t);
extern wchar_t *__wmempcpy_chk(wchar_t *, const wchar_t *, size_t, size_t);
extern wchar_t *__wmemset_chk(wchar_t *, wchar_t, size_t, size_t);
extern wchar_t *__wcsncpy_chk(wchar_t *, const wchar_t *, size_t, size_t);
extern wchar_t *__wcpncpy_chk(wchar_t *, const wchar_t *, size_t, size_t);
extern wchar_t *__wcsncat_chk(wchar_t *, const wchar_t *, size_t, size_t);
static const char c[1] = {'x'};
static const wchar_t w[1] = {L'x'};
static const char cs[2] = "x";
static const wchar_t ws[2] = L"x";
int main(void) {
  size_t n = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(n == 0);
  char *d = (char *)c;
  wchar_t *wd = (wchar_t *)w;
  assert(__strncpy_chk(d, (const char *)0, n, n) == d);
  assert(__stpncpy_chk(d, (const char *)0, n, n) == d);
  assert(__wmemcpy_chk(wd, (const wchar_t *)0, n, n) == wd);
  assert(__wmemmove_chk(wd, (const wchar_t *)0, n, n) == wd);
  assert(__wmempcpy_chk(wd, (const wchar_t *)0, n, n) == wd);
  assert(__wmemset_chk(wd, L'a', n, n) == wd);
  assert(__wcsncpy_chk(wd, (const wchar_t *)0, n, n) == wd);
  assert(__wcpncpy_chk(wd, (const wchar_t *)0, n, n) == wd);
  // glibc's strncat terminates only after copying a character.
  assert(__strncat_chk((char *)cs, "abc", n, 2) == cs);
  assert(__wcsncat_chk((wchar_t *)ws, L"abc", n, 2) == ws);
  assert(c[0] == 'x' && w[0] == L'x');
}
