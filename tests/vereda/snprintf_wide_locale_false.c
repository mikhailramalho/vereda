// RUN: --unwind 8
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <locale.h>
#include <stdio.h>
#include <wchar.h>
int main(void) {
  wchar_t w[] = {0x100, 0};
  char b[16];
  int n = 7;
  setlocale(LC_CTYPE, "C.UTF-8");
  snprintf(b, sizeof b, "%ls%n", w, &n);
  assert(n == 7);
}
