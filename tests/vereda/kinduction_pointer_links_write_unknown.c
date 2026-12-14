// RUN: --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// EXPECT: Inductive step k = 1 inconclusive
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A later write can invalidate the initial link closure. The bounded
// base does not reach the error and induction must not prove safety.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
struct node { unsigned value; struct node *next; };
extern struct node a, b;
void ext(void);
int main(void) {
  a.next = &b;
  b.next = &a;
  struct node *p = &a;
  unsigned cnt = 0;
  while (__VERIFIER_nondet_uint()) {
    cnt = (p != &a && p != &b) ? cnt + 1 : 0;
    if (cnt >= 2) reach_error();
    ext();
    p = p->next;
  }
  return 0;
}
