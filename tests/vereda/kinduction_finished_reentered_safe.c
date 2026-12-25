// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 12
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 12
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 1
// The base has finished the calls on every path through the first outer
// visit. Replaying that visit at depth one would cut the four-trip loop.
// EXPECT-NOT: finished by base case
// The constant loop also runs in every iteration of the unbounded loop,
// so the base case never covers all its invocations and it keeps its step.
// The false twin fails in the seventh invocation.
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
void reach_error(void) { abort(); }
unsigned total;
static void add4(void) {
  for (int i = 0; i < 4; i++)
    total++;
}
int main(void) {
  add4();
  while (__VERIFIER_nondet_int()) {
    add4();
    if (total % 4 != 0)
      reach_error();
  }
  return 0;
}
