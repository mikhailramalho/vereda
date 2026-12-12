// RUN: --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: a loop pointer recurrence with a shifted incoming value
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
struct node { unsigned value; struct node *next; } nodes[2];
int main(void) {
  nodes[0].next = nodes;
  nodes[1].next = nodes;
  struct node *p = nodes;
  while (__VERIFIER_nondet_uint()) {
    // The loaded pointer is shifted before returning to the header. Merely
    // closing over the unshifted loads would omit reachable pointer values.
    p = p->next + 1;
    if (p != nodes + 1) reach_error();
  }
  return 0;
}
