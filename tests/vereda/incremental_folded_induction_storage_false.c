// RUN: --property-file %S/properties/valid-memsafety.prp --k-induction --max-k-step 16384
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Exhausting an auxiliary induction graph must leave base bug finding active.
#include <stdlib.h>
int main(void) {
  char *p = malloc(8192);
  if (!p) return 0;
  for (unsigned i = 0; i <= 8192; ++i)
    p[i] = (char)i;
  free(p);
  return 0;
}
