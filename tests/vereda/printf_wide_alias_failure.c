// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <wchar.h>
#include <assert.h>
int main(void) {
  wchar_t w[] = {'a', 0};
  int last = 7;
  // The earlier %n stores 256 into w[0], creating the encoding error.
  printf("%256c%n%ls%n", 'a', (int *)w, w, &last);
  assert(w[0] == 0x100 && last == 7);
}
