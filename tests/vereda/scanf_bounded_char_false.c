// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <stdio.h>
int main(void) {
  char b[4] = "ABC";
  if (scanf("%3c", b) == 1) assert(b[0] == 0 || b[1] == 0 || b[2] == 0);
  return 0;
}
