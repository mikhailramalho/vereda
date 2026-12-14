// RUN: -m32 --k-induction --max-k-step 12 --no-summarize-array-loops
// RUN: -m64 --k-induction --max-k-step 12 --no-summarize-array-loops
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Inductive step unavailable
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Follow a link through a node modified in a prior iteration.
extern void __VERIFIER_assert(int);
struct node { unsigned v; struct node *next; };
static struct node a, b;
int main(void) {
  a.next = &b; b.next = &b;
  struct node *p = &a;
  for (unsigned i = 0; i < 8; ++i) {
    p = p->next;
    if (p->v < 5) ++p->v;
    if (i == 6) b.next = &a;
    __VERIFIER_assert(b.v <= 4);
  }
}
