// With pointer checks off, a read after free is not checked.
// RUN: --ub-pointer-check=false
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: invalidated dynamic object
#include <stdlib.h>

int main(void) {
  int *p = malloc(sizeof(int));
  if (!p)
    return 0;
  *p = 1;
  free(p);
  return *p;
}
