// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: NULL pointer
#include <stdio.h>
#include <wchar.h>
int main(void) {
  wchar_t w[] = {'a', 0x100, 0};
  // Precision stops before the encoding error, so the count store is reached.
  printf("%.*ls%n", 1, w, (int *)0);
}
