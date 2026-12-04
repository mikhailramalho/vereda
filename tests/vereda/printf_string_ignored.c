// RUN: --ub-pointer-check=false
// RUN: --property unreach-call
// RUN: --property no-overflow
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
int main(void) {
  char b[3] = {'a', 'b', 'c'};
  printf("%3s", b);
}
