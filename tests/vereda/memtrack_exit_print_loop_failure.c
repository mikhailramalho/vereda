// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// As memtrack_exit_loop_failure.c, but each failure may print before it
// exits, so the blocks that end the program hold a branch and a call (#880).
// They are walked once per failure, against that iteration's state and
// values: when the second allocation fails, n still holds the node that
// iteration made.
#include <stdio.h>
#include <stdlib.h>
struct node { struct node *next; int *data; };
int main(void) {
  struct node *head = 0;
  for (int i = 0; i < 3; i++) {
    struct node *n = malloc(sizeof *n);
    if (!n) {
      if (i)
        fprintf(stderr, "no node\n");
      exit(1);
    }
    n->data = malloc(sizeof(int));
    if (!n->data) {
      fprintf(stderr, "no data\n");
      exit(1);
    }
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
