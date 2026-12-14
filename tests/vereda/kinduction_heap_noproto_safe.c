// RUN: --std c17 -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// RUN: --std c17 -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 8
// EXPECT-NOT: Inductive step unavailable
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// In C17, () leaves the parameter list unspecified. On i386 Clang calls the
// variadic declaration through a zero-parameter function type.
#include <stdlib.h>
extern int __VERIFIER_nondet_int();
extern void reach_error(void);

struct node { struct node *next; unsigned bit; };
static struct node *head;

int main(void) {
  while (__VERIFIER_nondet_int()) {
    struct node *p = malloc(sizeof *p);
    if (!p) break;
    p->next = head;
    p->bit = (unsigned)__VERIFIER_nondet_int() & 1u;
    if (head && head->bit > 1) reach_error();
    head = p;
  }
}
// Vereda: unmet EXPECT: Proved by k-induction
// MODE: FUTURE
// Vereda: verdict UNKNOWN
