// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// As memtrack_exit_loop_failure.c, but the exit status is the iteration, so
// the block that exits takes i through a phi (LCSSA): each failure is walked
// with its own i and its own n (#880).
#include <stdlib.h>
struct node { struct node *next; int *data; };
int main(void) {
  struct node *head = 0;
  for (int i = 0; i < 3; i++) {
    struct node *n = malloc(sizeof *n);
    if (!n)
      exit(i);
    n->data = malloc(sizeof(int));
    if (!n->data)
      exit(i);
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
