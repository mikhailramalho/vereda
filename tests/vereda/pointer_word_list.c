// RUN: -m32 --unwind 6
// RUN: -m64 --unwind 6
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stdlib.h>

struct node { int value; struct node *volatile next; };

int main(void) {
  struct node *head = 0;
  for (int i = 0; i < 4; ++i) {
    struct node *p = malloc(sizeof *p);
    if (!p) abort();
    p->value = i;
    p->next = head;
    head = p;
  }
  int expected = 3;
  while (head) {
    assert(head->value == expected--);
    struct node *next = head->next;
    free(head);
    head = next;
  }
  assert(expected == -1);
}
