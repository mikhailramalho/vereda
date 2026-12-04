// Successful bounded string conversions guarantee a terminator and preserve the suffix.
// RUN: --unwind 5 -m32
// RUN: --unwind 5 -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <wchar.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char b[4] = {'x', 'x', 'x', 'z'};
  if (scanf("%3s", b) == 1) {
    __VERIFIER_assert(b[1] == 0 || b[2] == 0 || b[3] == 0);
    printf("%s", b);
  }
  char shortbuf[4] = {'x', 'x', 'x', 'z'};
  if (scanf("%1[abc]", shortbuf) == 1) {
    __VERIFIER_assert(shortbuf[1] == 0);
    __VERIFIER_assert(shortbuf[2] == 'x' && shortbuf[3] == 'z');
    printf("%s", shortbuf);
  }
  wchar_t two[3] = {0};
  if (scanf("%2ls", two) == 1) __VERIFIER_assert(two[2] == 0);
  wchar_t w[3] = {L'x', L'y', L'z'};
  if (scanf("%1ls", w) == 1) {
    __VERIFIER_assert(w[1] == 0 && w[2] == L'z');
    printf("%ls", w);
  }
}
