// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <wchar.h>
int main(void) {
  wchar_t w[] = {0x100, 0};
  printf("%ls%n", w, (int *)0);
}
