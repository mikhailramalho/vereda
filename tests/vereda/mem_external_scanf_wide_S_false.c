// RUN: --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// %2S is %2ls: a full-width success overwrites the last wide
// character with a terminator. A shorter conversion preserves it.
#include <stdio.h>
#include <wchar.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char s[] = "ab";
  wchar_t x[3] = {0, 0, 7};
  sscanf(s, "%2S", x);
  __VERIFIER_assert(x[2] == 7);
  return 0;
}
