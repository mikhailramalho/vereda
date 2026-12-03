// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// A pointer from bytes nothing wrote may be compared, copied and stored
// without failing; only dereferencing one does. Bytes written as integers
// (memset) hold no garbage.
#include <stdlib.h>
#include <string.h>
struct node {
  struct node *next;
};
int main(void) {
  struct node *a = malloc(sizeof *a), *b = malloc(sizeof *b);
  if (!a || !b) {
    free(a);
    free(b);
    return 0;
  }
  struct node *copy = a->next; // garbage, never dereferenced
  b->next = copy;
  int same = b->next == copy;
  memset(a, 0, sizeof *a);
  if (a->next)
    a->next->next = 0; // a->next is null
  free(a);
  free(b);
  return !same;
}
