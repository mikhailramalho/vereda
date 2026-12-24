// RUN: -m32 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp --no-scalar-reachability
// RUN: -m64 --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp --no-scalar-reachability
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT-NOT: Inductive step unavailable
// A foreign load supplies a pointer-bearing callback argument. A skipped
// callback can have changed both its link and its reachable scalar earlier.
extern void *__VERIFIER_nondet_pointer(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
struct node { unsigned *link; unsigned value; };
static unsigned observed;
static unsigned state;
static __attribute__((noinline)) void record(unsigned value) { state = value; }
static struct node object = { &observed, 0 };
static struct { unsigned prefix; struct node *root; } holder = { 0, &object };
static __attribute__((noinline)) unsigned invoke(unsigned (*callback)(struct node *)) {
  return callback(holder.root) & 1;
}
int main(void) {
  unsigned (*callback)(struct node *) =
      (unsigned (*)(struct node *))__VERIFIER_nondet_pointer();
  unsigned iteration = 0;
  while (__VERIFIER_nondet_uint()) {
    record(iteration == 0 ? invoke(callback) : 0);
    if (state > 1) reach_error();
    ++iteration;
  }
}
#ifdef VEREDA_NATIVE
#include <stdlib.h>
void reach_error(void) { exit(1); }
static unsigned native_callback(struct node *p) {
  *p->link = 1;
  p->link = &p->value;
  return 3;
}
void *__VERIFIER_nondet_pointer(void) { return (void *)native_callback; }
unsigned __VERIFIER_nondet_uint(void) {
  static unsigned calls;
  return calls++ < 32;
}
#endif
