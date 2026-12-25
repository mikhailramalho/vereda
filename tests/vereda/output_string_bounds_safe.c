// RUN: --property valid-memsafety -D CASE=0
// RUN: -m32 --property valid-memsafety -D CASE=0
// RUN: --property valid-memsafety -D CASE=1
// RUN: -m32 --property valid-memsafety -D CASE=1
// RUN: --property valid-memsafety -D CASE=2
// RUN: -m32 --property valid-memsafety -D CASE=2
// RUN: --property valid-memsafety -D CASE=3
// RUN: -m32 --property valid-memsafety -D CASE=3
// RUN: --property valid-memsafety -D CASE=4
// RUN: -m32 --property valid-memsafety -D CASE=4
// RUN: --property valid-memsafety -D CASE=5
// RUN: -m32 --property valid-memsafety -D CASE=5
// RUN: --property valid-memsafety -D CASE=6
// RUN: -m32 --property valid-memsafety -D CASE=6
// RUN: --property valid-memsafety -D CASE=7
// RUN: -m32 --property valid-memsafety -D CASE=7
// RUN: --property valid-memsafety -D CASE=8
// RUN: -m32 --property valid-memsafety -D CASE=8
// RUN: --property valid-memsafety -D CASE=9
// RUN: -m32 --property valid-memsafety -D CASE=9
// RUN: --property valid-memsafety -D CASE=10
// RUN: -m32 --property valid-memsafety -D CASE=10
// RUN: --property valid-memsafety -D CASE=11
// RUN: -m32 --property valid-memsafety -D CASE=11
// RUN: --property valid-memsafety -D CASE=12
// RUN: -m32 --property valid-memsafety -D CASE=12
// RUN: --property valid-memsafety -D CASE=13
// RUN: -m32 --property valid-memsafety -D CASE=13
// RUN: --property valid-memsafety -D CASE=14
// RUN: -m32 --property valid-memsafety -D CASE=14
// RUN: --property valid-memsafety -D CASE=15
// RUN: -m32 --property valid-memsafety -D CASE=15
// RUN: --property valid-memsafety -D CASE=16
// RUN: -m32 --property valid-memsafety -D CASE=16
// RUN: --property valid-memsafety -D CASE=17
// RUN: -m32 --property valid-memsafety -D CASE=17
// RUN: --property valid-memsafety -D CASE=18
// RUN: -m32 --property valid-memsafety -D CASE=18
// RUN: --property valid-memsafety -D CASE=19
// RUN: -m32 --property valid-memsafety -D CASE=19
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Output calls whose strings end, at an unknown place or in their last
// character, or whose precision or an earlier failure ends the read in time.
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
int fputs_unlocked(const char *, FILE *);
extern int __VERIFIER_nondet_int(void);
extern char __VERIFIER_nondet_char(void);
int main(void) {
  char s[2] = {'a', 0}, open[2] = {'a', 'b'}, any[4], *null = 0;
  wchar_t w[2] = {L'a', 0}, wopen[2] = {L'a', L'b'}, nonascii[2] = {0x4e2d, 0x6587}, b[20];
  int n = __VERIFIER_nondet_int();
  if (n < 0 || n > 2)
    return 0;
  for (int i = 0; i < 3; ++i)
    any[i] = __VERIFIER_nondet_char();
  any[3] = 0;
  switch (CASE) {
  case 0: fputs_unlocked(s, stdout); break;
  case 1: fputs_unlocked(any, stdout); break;
  case 2: wprintf(L"%s", s); break;
  case 3: wprintf(L"%s", any); break;
  case 4: wprintf(L"%ls", w); break;
  case 5: wprintf(L"%.2s", open); break;
  case 6: wprintf(L"%.*ls", 2, wopen); break;
  case 7: wprintf(L"%s", null); break;
  case 8: wprintf(L"%.2ls", nonascii); break;
  case 9: fwprintf(stdout, L"a%d%S", 1, w); break;
  case 10: swprintf(b, 20, L"%d%s", 1, s); break;
  case 11: swprintf(b, 2, L"abc%s", s); break;
  case 12: fputws(w, stdout); break;
  case 13: printf("%ls", null); break;
  case 14: printf("%ls", w); break;
  case 15: printf("%.2ls", wopen); break;
  case 16: printf("%ls%s", L"\u4e2d", s); break;
  case 17: printf("%.*s", n, open); break;
  case 19: printf("%.2ls", nonascii); break;
  case 18: printf("%s\n", any); break;
  }
}
