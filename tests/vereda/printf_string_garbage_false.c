// RUN: -m32 --multi-property
// RUN: -m64 --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: invalid pointer
// A pointer loaded from unwritten heap bytes retains garbage provenance.
#include <stdio.h>
#include <stdlib.h>
int main(void) {
  char **slot = malloc(sizeof *slot);
  if (!slot)
    return 0;
  printf("%s", *slot);
  free(slot);
}
