// RUN: --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: a loop pointer recurrence writing its link object
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The error needs more than one base iteration. At this bound induction
// must refuse the stale closure, rather than incorrectly proving safety.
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
