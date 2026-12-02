// RUN: --property-file %S/properties/valid-memcleanup.prp
// EXPECT: ^TRUE$
// valid-memcleanup: abort is an abnormal end, which the check leaves out
// (#31).
#include <stdlib.h>
int main(void) {
  int *p = malloc(sizeof *p);
  if (p)
    abort();
  return 0;
}
