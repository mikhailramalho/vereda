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
// RUN: --property valid-memsafety -D CASE=20
// RUN: -m32 --property valid-memsafety -D CASE=20
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_DEREF$
// Output calls that read past the end of a string with no zero, or read a
// null or freed one.
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
int fputs_unlocked(const char *, FILE *);
extern int __VERIFIER_nondet_int(void);
extern char __VERIFIER_nondet_char(void);
int main(void) {
  char s[2] = {'a', 'b'}, *null = 0, *gone = malloc(8);
  wchar_t w[2] = {L'a', L'b'}, b[20];
  int n = __VERIFIER_nondet_int();
  if (!gone)
    return 0;
  free(gone);
  switch (CASE) {
  case 0: fputs_unlocked(s, stdout); break;
  case 1: fputs_unlocked(null, stdout); break;
  case 2: fputs_unlocked(gone, stdout); break;
  case 3: wprintf(L"%s", s); break;
  case 4: wprintf(L"%ls", w); break;
  case 5: wprintf(L"%.3s", s); break;
  case 6: wprintf(L"%.*ls", 3, w); break;
  case 7: wprintf(L"%.*s", -1, s); break;
  case 8: fwprintf(stdout, L"a%d%S", 1, w); break;
  case 9: swprintf(b, 20, L"%d%s", 1, s); break;
  case 10: swprintf(b, 20, L"%2$ls", 1, w); break;
  case 11: fputws(w, stdout); break;
  case 12: fputws((wchar_t *)gone, stdout); break;
  case 13: wprintf(L"%s", gone); break;
  case 14: printf("%ls", w); break;
  case 15: printf("%.3ls", w); break;
  case 16: printf("%ls%s", L"a", s); break;
  case 17: printf("%.*s", n > 3 ? 3 : n, s); break;
  case 18: printf("%s\n", s); break;
  case 20: fputws((wchar_t *)null, stdout); break;
  case 19: fprintf(stdout, "%s", s); break;
  }
}
