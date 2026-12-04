// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: NULL pointer
#include <stdio.h>
#include <wchar.h>
int main(void) {
  wchar_t w[] = {0xE0000, 0xE007F, 0};
  printf("%ls%n", w, (int *)0);
}
