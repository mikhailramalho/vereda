// RUN: --unwind 12
// RUN: -m32 --unwind 12
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <locale.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
int main(void) {
  setlocale(LC_CTYPE, "C.UTF-8");
  wchar_t w[] = {'A', 'B', 0};
  char b[16];
  int n = 7;
  assert(snprintf(b, sizeof b, "P%ls%nZ", w, &n) == 4);
  assert(n == 3 && strcmp(b, "PABZ") == 0);
  assert(snprintf(b, sizeof b, "P%lc%nZ", (wint_t)0, &n) == 3);
  assert(n == 2 && b[0] == 'P' && b[1] == 0 && b[2] == 'Z' && b[3] == 0);
}
