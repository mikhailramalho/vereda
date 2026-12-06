// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stdio.h>
int main(void) {
  char b[4] = {'A', 'B', 'C', 'D'};
  if (scanf("%3[abc]", b) == 1) {
    assert(b[1] == 0 || b[2] == 0 || b[3] == 0);
    assert(b[3] == 0 || b[3] == 'D');
  }
  return 0;
}
