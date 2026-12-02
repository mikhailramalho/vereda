// RUN: --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: NULL pointer
// malloc may fail: writing to its result unchecked fails.
#include <stdlib.h>
int main(void) {
  int *p = malloc(sizeof(int));
  *p = 1;
  free(p);
  return 0;
}
