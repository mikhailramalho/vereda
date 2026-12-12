// RUN: --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
struct node { unsigned value; struct node *next; };
struct node a, b;
int main(void) {
  a.next = &b;
  b.next = &a;
  struct node *p = &a;
  while (__VERIFIER_nondet_uint()) {
    p = *(struct node **)((unsigned long)p + __builtin_offsetof(struct node, next));
    if (p != &a && p != &b) reach_error();
  }
  return 0;
}
