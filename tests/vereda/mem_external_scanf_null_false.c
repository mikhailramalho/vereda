// sscanf's %d stores through its argument, which must not be null (#718).
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: NULL pointer
#include <stdio.h>

int main(void) {
  int *p = 0;
  sscanf("12", "%d", p);
  return 0;
}
