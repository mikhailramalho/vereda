// RUN: --unwind 12
// RUN: --unwind 12 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stddef.h>
#include <wchar.h>
extern char *__stpncpy_chk(char *, const char *, size_t, size_t);
extern char *__strncpy_chk(char *, const char *, size_t, size_t);
extern char *__strncat_chk(char *, const char *, size_t, size_t);
extern wchar_t *__wcpncpy_chk(wchar_t *, const wchar_t *, size_t, size_t);
extern wchar_t *__wcsncat_chk(wchar_t *, const wchar_t *, size_t, size_t);
extern wchar_t *__wmemmove_chk(wchar_t *, const wchar_t *, size_t, size_t);
extern size_t __VERIFIER_nondet_ulong(void);
extern void __VERIFIER_assume(int);
int main(void) {
  size_t cap = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(cap == 3);
  char d[4] = "xyz", src[2] = {'a','b'};
  assert(__stpncpy_chk(d, src, 2, cap) == d + 2);
  assert(d[0]=='a' && d[1]=='b' && d[2]=='z');
  assert(__strncpy_chk(d, (const char *)0, 0, 0) == d);
  assert(__stpncpy_chk(d, (const char *)0, 0, 0) == d);
  d[0]=0;
  assert(__strncat_chk(d, src, 2, cap)==d);
  assert(d[0]=='a' && d[1]=='b' && d[2]==0);
  assert(__strncat_chk(d, (const char *)0, 0, cap)==d);
  wchar_t w[4]=L"xyz", ws[2] = {L'a',L'b'};
  assert(__wcpncpy_chk(w,ws, 2,  cap)==w+2);
  assert(w[0]==L'a' && w[1]==L'b' && w[2]==L'z');
  assert(__wcpncpy_chk(w,(const wchar_t *)0,0,0)==w);
  w[0]=0;
  assert(__wcsncat_chk(w,ws, 2,  cap)==w);
  assert(w[0]==L'a' && w[1]==L'b' && w[2]==0);
  assert(__wcsncat_chk(w,(const wchar_t *)0,0, cap)==w);
  assert(__wmemmove_chk(w+1,w, 2,  cap)==w+1);
  assert(w[0]==L'a' && w[1]==L'a' && w[2]==L'b');
  assert(__wmemmove_chk(w,w+1,2,cap)==w);
  assert(w[0]==L'a' && w[1]==L'b');
}
