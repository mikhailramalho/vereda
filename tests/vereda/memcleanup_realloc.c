// RUN: --property-file %S/properties/valid-memcleanup.prp
// EXPECT: ^TRUE$
// valid-memcleanup: realloc frees the old object when it moves it, and
// keeps it when it fails, so freeing what is live cleans up (#31).
#include <stdlib.h>
int main(void) {
  char *p = malloc(4);
  if (!p)
    return 0;
  char *q = realloc(p, 8);
  free(q ? q : p);
  return 0;
}
