// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: array bounds
#include <stdio.h>

int main(void) {
  _Alignas(char *) char bytes[sizeof(char *) - 1];
  scanf("%1ms", (char **)bytes);
  return 0;
}
