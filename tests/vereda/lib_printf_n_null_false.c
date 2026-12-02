// printf's %n stores through its argument, which must not be null (#717).
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: NULL pointer
#include <stdio.h>

int main(void) {
  int *p = 0;
  printf("ab%n", p);
  return 0;
}
