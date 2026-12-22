// RUN: -m32 --unwind 2 --termination --prune-const-writes
// RUN: -m64 --unwind 2 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
#include <stdlib.h>
extern int __VERIFIER_nondet_int(void);
struct node { struct node *next; };
static struct node a, b, c, d;
int main(void) {
  a.next = &b;
  b.next = &c;
  c.next = &d;
  d.next = 0;
  struct node *p = &a;
  while (p) {
    if (p == &c && __VERIFIER_nondet_int()) {
      struct node *fresh = calloc(1, sizeof *fresh);
      if (fresh)
        fresh->next = &a;
      c.next = fresh;
    }
    p = p->next;
  }
  return 0;
}
