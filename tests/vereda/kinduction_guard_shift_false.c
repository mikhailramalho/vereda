// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 5
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 5
// A symbolic exit keeps the first base bound open so induction must exercise
// the guard before the scheduled base reaches the error.
// EXPECT: Inductive step
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
// A closure over unshifted loads sees only nodes[0]. The actual
// backedge advances one node at a time.
static struct node { struct node *next; } nodes[7];
int main(void) {
  nodes[0].next = nodes;
  nodes[1].next = nodes + 1;
  nodes[2].next = nodes + 2;
  nodes[3].next = nodes + 3;
  nodes[4].next = nodes + 4;
  struct node *p = nodes;
  for (unsigned i = 0; i < 5 && __VERIFIER_nondet_uint(); ++i) {
    p = p->next + 1;
    if (p == nodes + 5) reach_error();
  }
  return 0;
}
