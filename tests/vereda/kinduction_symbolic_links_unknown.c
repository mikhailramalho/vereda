// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 1
// EXPECT: writing an object that may hold pointers
// EXPECT: ^VERIFICATION UNKNOWN
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

struct node { unsigned value; struct node *next; };
static struct node a, b, c, d;
int main(void) {
  a.next = __VERIFIER_nondet_uint() ? &b : &c;
  b.next = &a;
  c.next = &a;
  d.next = &d;
  struct node *p = &a;
  while (__VERIFIER_nondet_uint()) {
    if (__VERIFIER_nondet_uint()) c.next = &d;
    p = p->next;
    if (p != &a && p != &b && p != &c) reach_error();
  }
  return 0;
}
