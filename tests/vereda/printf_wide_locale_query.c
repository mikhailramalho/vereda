// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <wchar.h>
#include <locale.h>
#include <assert.h>
int main(void) {
  wchar_t w[] = {0x100, 0};
  int n = 7;
  setlocale(LC_CTYPE, 0);
  setlocale(LC_NUMERIC, "C.UTF-8");
  printf("%ls%n", w, &n);
  assert(n == 7);
}
