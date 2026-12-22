// RUN: -m32 --unwind 2 --termination --prune-const-writes
// RUN: -m64 --unwind 2 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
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
