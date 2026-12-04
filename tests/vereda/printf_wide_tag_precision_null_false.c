// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: NULL pointer
#include <stdio.h>
#include <wchar.h>
int main(void) {
  // The tag character writes no byte, so the precision stops after 'A',
  // before U+0100.
  wchar_t w[] = {0xE0041, 'A', 0x100, 0};
  printf("%.1ls%n", w, (int *)0);
}
