// RUN: --unwind 8
// RUN: --unwind 8 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stddef.h>
#include <wchar.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
extern char *__strcat_chk(char *, const char *, size_t);
extern char *__strncat_chk(char *, const char *, size_t, size_t);
extern wchar_t *__wcscpy_chk(wchar_t *, const wchar_t *, size_t);
extern wchar_t *__wcpcpy_chk(wchar_t *, const wchar_t *, size_t);
extern wchar_t *__wcscat_chk(wchar_t *, const wchar_t *, size_t);
extern wchar_t *__wcsncat_chk(wchar_t *, const wchar_t *, size_t, size_t);
int main(void) {
  size_t cap = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(cap <= 1);
  unsigned op = __VERIFIER_nondet_uint();
  __VERIFIER_assume(op < 6);
  char d[2] = "", s[1] = {'a'};
  wchar_t w[2] = L"", ws[1] = {L'a'};
  char *dst = cap ? d : (char *)0;
  const char *src = cap ? s : (const char *)0;
  wchar_t *wdst = cap ? w : (wchar_t *)0;
  const wchar_t *wsrc = cap ? ws : (const wchar_t *)0;
  // Every call must abort before looking for a NUL beyond the supplied
  // bound. In particular, s and ws have no readable second character.
  switch (op) {
  case 0: __strcat_chk(dst, src, cap); break;
  case 1: __strncat_chk(dst, src, 4, cap); break;
  case 2: __wcscpy_chk(wdst, wsrc, cap); break;
  case 3: __wcpcpy_chk(wdst, wsrc, cap); break;
  case 4: __wcscat_chk(wdst, wsrc, cap); break;
  case 5: __wcsncat_chk(wdst, wsrc, 4, cap); break;
  }
  assert(0);
}
