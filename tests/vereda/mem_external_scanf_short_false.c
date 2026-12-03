// %d stores an int, 4 bytes, into a short's 2 (#718).
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: .*bounds
#include <stdio.h>

int main(void) {
  short s;
  sscanf("12", "%d", (int *)&s);
  return s;
}
