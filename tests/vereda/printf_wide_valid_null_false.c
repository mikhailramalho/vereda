// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: NULL pointer
#include <stdio.h>
#include <wchar.h>
int main(void) {
  wchar_t empty[] = {0};
  printf("%ls%n", empty, (int *)0);
}
