// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: Checking base bound k = 3 before resuming historical induction
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: Proved by k-induction
#include <stdlib.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
struct node { unsigned value; };
struct box { struct node *p; };
static struct box *holder;
__attribute__((noinline)) static struct node *allocate(void) {
  return malloc(sizeof(struct node));
}
int main(void) {
  holder = malloc(sizeof *holder);
  if (!holder) return 0;
  holder->p = allocate();
  if (!holder->p) return 0;
  holder->p->value = 0;
  while (__VERIFIER_nondet_uint()) {
    struct node *p = allocate();
    if (!p) break;
    p->value = 7;
    ++holder->p->value;
    if (holder->p->value == 3) reach_error();
    free(p);
  }
  free(holder->p);
  free(holder);
  return 0;
}
