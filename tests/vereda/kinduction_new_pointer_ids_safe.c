// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8 --no-summarize-array-loops
// RUN: -m32 -DCOPY --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8 --no-summarize-array-loops
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8 --no-summarize-array-loops
// RUN: -m64 -DCOPY --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 8 --no-summarize-array-loops
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT-NOT: Inductive step unavailable
// A store or transfer introduces an ID absent from slot's entry value.
// Its later indirect writes must be included in the arbitrary-header plan.
#include <string.h>
extern void reach_error(void);
static unsigned x, other;
static struct { unsigned *p; unsigned padding; } slot = { &other, 0 };
#ifdef COPY
static unsigned *source = &x;
#endif
int main(void) {
  for (unsigned i = 0; i < 8; ++i) {
    if (i == 4) {
#ifdef COPY
      memmove(&slot.p, &source, sizeof slot.p);
#else
      slot.p = &x;
#endif
    }
    if (*slot.p < 1) ++*slot.p;
    if (x > 1) reach_error();
  }
}
