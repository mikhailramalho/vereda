// A successful bounded %s always writes a terminator.
// RUN: --unwind 4 -m32
// RUN: --unwind 4 -m64
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char b[4] = {'x', 'x', 'x', 'z'};
  if (scanf("%3s", b) == 1)
    __VERIFIER_assert(b[1] != 0 && b[2] != 0 && b[3] != 0);
}
