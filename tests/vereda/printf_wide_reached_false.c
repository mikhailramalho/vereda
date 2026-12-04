// RUN: --unwind 8
// RUN: -m32 --unwind 8
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
#include <wchar.h>
#include <assert.h>
int main(void) {
  wchar_t w[] = {0x100, 0};
  // The first %n changes the input before %ls examines it. It is now empty,
  // so the last %n is reached and changes last from -1 to a count.
  int last = -1;
  printf("%n%ls%n", (int *)w, w, &last);
  assert(last == -1);
}
