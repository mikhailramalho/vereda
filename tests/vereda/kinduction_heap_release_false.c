// RUN: -m32 --property valid-free --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property valid-free --incremental-bmc --k-induction --max-k-step 8
// EXPECT: invalidated dynamic object freed
// EXPECT: ^VERIFICATION FAILED$
#include <stdlib.h>
int main(void) {
  int *previous = 0;
  for (unsigned i = 0; i < 5; ++i) {
    int *p = malloc(sizeof *p);
    if (!p) break;
    free(previous);
    if (i == 3) free(previous);
    previous = p;
  }
  free(previous);
}
