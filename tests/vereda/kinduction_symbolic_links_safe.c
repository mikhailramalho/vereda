// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

struct node { unsigned value; struct node *next; };
static struct node a, b, c, d;
int main(void) {
  a.next = __VERIFIER_nondet_uint() ? &b : &c;
  b.next = &a;
  c.next = &d;
  d.next = &d;
  struct node *p = &a;
  while (__VERIFIER_nondet_uint()) {
    p = p->next;
    if (p != &a && p != &b && p != &c && p != &d) reach_error();
  }
  return 0;
}
