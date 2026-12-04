// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <wchar.h>
#include <assert.h>
int main(void) {
  wchar_t w[] = {0x100, 0};
  int n = 7;
  printf("%ls%n", w, &n);
  assert(n == 7);
  printf("%lc%n", (wint_t)0x100, &n);
  assert(n == 7);
}
