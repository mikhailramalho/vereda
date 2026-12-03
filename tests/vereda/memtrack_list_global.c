// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// valid-memtrack (#32): a list reachable from a global at main's return.
#include <stdlib.h>
struct node {
  struct node *next;
  int v;
};
struct node *g;
int main(void) {
  for (int i = 0; i < 3; ++i) {
    struct node *n = malloc(sizeof *n);
    if (!n)
      return 0;
    n->next = g;
    g = n;
  }
  return 0;
}
