// sscanf's %d stores through its argument, which must not be freed (#718).
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: invalidated dynamic object
#include <stdio.h>
#include <stdlib.h>

int main(void) {
  int *p = malloc(sizeof *p);
  if (!p)
    return 0;
  free(p);
  sscanf("12", "%d", p);
  return 0;
}
