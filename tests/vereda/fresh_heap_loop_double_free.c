// Fresh allocations after earlier frees retain exact lifetime checks.
// RUN: -m64 --no-incremental-bmc --unwind 301
// RUN: -m32 --no-incremental-bmc --unwind 301
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
int main(void) {
  for (int i = 0; i < 300; ++i) {
    int *p = malloc(sizeof(int));
    if (!p) return 0;
    *p = i;
    free(p);
    if (i == 299) free(p);
  }
  return 0;
}
