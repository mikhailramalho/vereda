// RUN: --unwind 4
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A local read inside its block through a pointer kept on the heap.
#include <stdlib.h>
int main(void) {
  int **cell = malloc(sizeof *cell);
  if (!cell)
    return 0;
  int r;
  {
    int l = 1;
    *cell = &l;
    **cell = 2;
    r = **cell - 2;
  }
  free(cell);
  return r;
}
