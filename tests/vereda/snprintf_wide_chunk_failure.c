// RUN: --unwind 320
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stdio.h>
#include <wchar.h>
int main(void) {
  wchar_t w[301];
  for (int i = 0; i < 299; ++i)
    w[i] = 'A';
  w[299] = 0x100;
  w[300] = 0;
  char b[400];
  int n = 7;
  assert(snprintf(b, sizeof b, "P%ls%nZ", w, &n) < 0);
  assert(n == 7 && b[0] == 'P' && b[256] == 'A' && b[257] == 0);
  assert(snprintf(b, sizeof b, "P%5.300ls%nZ", w, &n) < 0);
  assert(n == 7 && b[0] == 'P' && b[1] == 0);
}
