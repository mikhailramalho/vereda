// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// A whole-pointer memcpy must also transfer the object's provenance.
#include <stdlib.h>
#include <string.h>
struct node { struct node *next; };
struct node *g;
int main(void) {
  g = malloc(sizeof *g);
  if (!g) return 0;
  struct node *link = malloc(sizeof *link);
  memcpy(&g->next, &link, sizeof link);
  return 0;
}
