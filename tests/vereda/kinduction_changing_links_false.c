// RUN: --property-file %S/properties/unreach-call.prp -m32 --k-induction --max-k-step 5
// RUN: --property-file %S/properties/unreach-call.prp -m64 --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

struct node { struct node *next; };
static struct node a, b, c;
int main(void) {
  a.next = &b;
  b.next = &a;
  c.next = &c;
  struct node *p = __VERIFIER_nondet_uint() ? &a : &b;
  while (__VERIFIER_nondet_uint()) {
    if (p == &c) reach_error();
    p = p->next;
    if (__VERIFIER_nondet_uint()) b.next = &c;
  }
  return 0;
}
