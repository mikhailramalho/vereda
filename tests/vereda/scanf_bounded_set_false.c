// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION FAILED$
#include <assert.h>
#include <stdio.h>
int main(void) {
  char b[4] = {'A', 'B', 'C', 'D'};
  if (scanf("%3[abc]", b) == 1) {
    assert(b[3] == 0);
  }
  return 0;
}
