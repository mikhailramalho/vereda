// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// main returns from inside the loop when an allocation fails, after it
// puts the list in a global, which still holds it when the program ends
// (#880).
#include <stdlib.h>
struct node { struct node *next; };
struct node *kept;
int main(void) {
  struct node *head = 0;
  for (int i = 0; i < 3; i++) {
    struct node *n = malloc(sizeof *n);
    if (!n) {
      kept = head;
      return -1;
    }
    n->next = head;
    head = n;
  }
  kept = head;
  return 0;
}
