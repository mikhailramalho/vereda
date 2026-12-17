// RUN: -m32 --property termination --unwind 2
// RUN: -m64 --property termination --unwind 2
// EXPECT: ^UNKNOWN$
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
struct node { int data; struct node *next; };
static struct node a, b, c, d;
static struct node *make(void) {
  if (__VERIFIER_nondet_int())
    return malloc(sizeof(struct node));
  return calloc(1, sizeof(struct node));
}
int main(void) {
  a.next = &b;
  b.next = &c;
  c.next = &d;
  d.next = 0;
  struct node *p = &a;
  while (p) {
    if (p == &c && __VERIFIER_nondet_int())
      c.next = make();
    p = p->next;
  }
  return 0;
}
