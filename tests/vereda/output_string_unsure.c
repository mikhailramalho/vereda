// RUN: -D CASE=0
// RUN: -D CASE=1
// RUN: -D CASE=2
// RUN: -m32 -D CASE=0
// EXPECT: ^VERIFICATION UNKNOWN: incomplete: a bad string read that a conversion before it may prevent
// Whether these calls read past s depends on the locale: a character it
// cannot convert ends the call. A full buffer ends swprintf the same way.
#include <stdio.h>
#include <wchar.h>
int main(void) {
  char s[2] = {'a', 'b'}, high[2] = {'a', (char)200};
  wchar_t b[2];
  switch (CASE) {
  case 0: printf("%ls%s", L"\u4e2d", s); break;
  case 1: wprintf(L"%.2s", high); break;
  case 2: swprintf(b, 2, L"abc%s", s); break;
  }
}
