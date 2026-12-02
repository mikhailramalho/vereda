// %5s stores up to 5 characters and a null, 6 bytes, into 2 (#718).
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: array bounds violated
#include <stdio.h>

int main(void) {
  char buf[2];
  sscanf("hello", "%5s", buf);
  return 0;
}
