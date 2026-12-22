// RUN: --k-induction -m32 --max-k-step 6 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: --k-induction -m64 --max-k-step 6 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: in pointer set @a @b
// EXPECT: entry_type: "invariant_set"
// EXPECT-NOT: Inductive step unavailable
// The callee writes another member of the proposed pointer set.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
struct Node { struct Node *next; };
struct Node a, b, c;
static __attribute__((noinline)) void change(struct Node *slot) {
  slot->next = &b;
}
int main(void) {
  a.next = &b;
  b.next = &a;
  struct Node *p = &a;
  unsigned i = 0;
  while (__VERIFIER_nondet_uint()) {
    if (++i == 5) change(p);
    p = p->next;
    if (p != &a && p != &b) reach_error();
  }
}
