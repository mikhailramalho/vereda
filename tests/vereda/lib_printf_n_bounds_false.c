// A * width takes the argument before the one it applies to, so %n's is
// the pointer, and %n stores an int, 4 bytes, into 2 (#717).
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: array bounds violated
#include <stdio.h>

int main(void) {
  char b[2];
  printf("%*d%n", 2, 5, (int *)b);
  return 0;
}
