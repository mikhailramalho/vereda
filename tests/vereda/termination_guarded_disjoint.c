// RUN: -m32 --unwind 2 --termination --prune-const-writes
// RUN: -m64 --unwind 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
struct node { struct node *next; };
static struct node a, b, c, d, e;
struct node *saved;
int main(void) {
  a.next = &b;
  b.next = &c;
  c.next = &d;
  d.next = 0;
  e.next = 0;
  struct node *p = &a;
  while (p) {
    saved = malloc(sizeof(struct node));
    if (__VERIFIER_nondet_int())
      c.next = &e;
    p = p->next;
  }
  return 0;
}
