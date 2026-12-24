// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 2 --folded-term-budget 0
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 2 --folded-term-budget 0
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
struct node { unsigned payload; struct node *next; };
static struct node a, b, c, d;
int main(void) {
  a.next = &b;
  b.next = &c;
  c.next = &d;
  d.next = 0;
  struct node *p = &a;
  while (p) {
    p = p->next;
    if (p && p != &b && p != &c && p != &d) reach_error();
  }
  return 0;
}
