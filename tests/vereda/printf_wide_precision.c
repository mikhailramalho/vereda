// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <wchar.h>
#include <assert.h>
int main(void) {
  wchar_t w[] = {'a', 0x100, 0};
  int n = 7;
  printf("%.1ls%n", w, &n);
  // Count values after strings remain nondeterministic, but the next failed
  // conversion must leave the value it receives untouched.
  n = 7;
  printf("%.2ls%n", w, &n);
  assert(n == 7);
  printf("%.*ls%n", -1, w, &n);
  assert(n == 7);
  printf("%.0ls%lc%n", (wchar_t *)0, (wint_t)0x100, &n);
  assert(n == 7);
}
