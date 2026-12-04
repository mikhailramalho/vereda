// RUN: --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^TRUE$
// As memtrack_exit_loop_failure.c, but a function of the program exits. Each
// call is walked in its own frame, with main's values of that iteration as
// roots (#880).
#include <stdlib.h>
struct node { struct node *next; int *data; };
static void fail(void) { exit(1); }
int main(void) {
  struct node *head = 0;
  for (int i = 0; i < 3; i++) {
    struct node *n = malloc(sizeof *n);
    if (!n)
      fail();
    n->data = malloc(sizeof(int));
    if (!n->data)
      fail();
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
