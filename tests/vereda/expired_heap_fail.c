// RUN: --unwind 4
// EXPECT: dereference failure: accessed expired variable pointer
// EXPECT: ^VERIFICATION FAILED$
// A local read after its block ended, through a pointer kept on the heap.
#include <stdlib.h>
int main(void) {
  int **cell = malloc(sizeof *cell);
  if (!cell)
    return 0;
  {
    int l = 1;
    *cell = &l;
    **cell = 2;
  }
  int r = **cell - 2;
  free(cell);
  return r;
}
