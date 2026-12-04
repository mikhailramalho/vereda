// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: NULL pointer
#include <stdio.h>
#include <wchar.h>
int main(void) {
  printf("%lc%n", (wint_t)'a', (int *)0);
}
