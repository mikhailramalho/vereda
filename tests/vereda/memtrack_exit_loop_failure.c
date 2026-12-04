// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// valid-memtrack at an exit that every iteration's allocation failure
// reaches (#880): when the second allocation fails, n still holds the node
// that iteration made, and head the ones before. Each failure is checked
// against its own iteration's state and values, not the last iteration's.
#include <stdlib.h>
struct node { struct node *next; int *data; };
int main(void) {
  struct node *head = 0;
  for (int i = 0; i < 3; i++) {
    struct node *n = malloc(sizeof *n);
    if (!n)
      exit(1);
    n->data = malloc(sizeof(int));
    if (!n->data)
      exit(1);
    n->next = head;
    head = n;
  }
  while (head) {
    struct node *next = head->next;
    free(head->data);
    free(head);
    head = next;
  }
  return 0;
}
