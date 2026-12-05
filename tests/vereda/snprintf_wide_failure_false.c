// RUN: --unwind 8
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <stdio.h>
#include <wchar.h>
int main(void) {
  wchar_t w[] = {0x100, 0};
  char b[16];
  int n = 7;
  snprintf(b, sizeof b, "%ls%n", w, &n);
  assert(n != 7);
}
