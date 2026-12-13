// RUN: -m32 --property termination --unwind 2
// RUN: -m64 --property termination --unwind 2
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^TRUE$
extern unsigned __VERIFIER_nondet_uint(void);
struct node { struct node *next; };
static struct node a, b, c, d, e;
int main(void) {
  a.next = &b;
  b.next = __VERIFIER_nondet_uint() ? &c : &d;
  c.next = &b;
  d.next = &e;
  e.next = 0;
  struct node *p = &a;
  while (p) p = p->next;
  return 0;
}
