// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
#include <wchar.h>
#include <assert.h>
int main(void) {
  int last = -1;
  printf("%.0ls%n", (wchar_t *)0, &last);
  assert(last == -1);
}
