// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-inductive-step 3 --max-k-step 240 --no-scalar-reachability
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-inductive-step 3 --max-k-step 240 --no-scalar-reachability
// EXPECT-NOT: Inductive step k = (?:[4-9]|[1-9][0-9]+)[ ]
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction at bound 1
// EXPECT-NOT: finished by base case
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
void reach_error(void) { abort(); }
int main(void) {
  unsigned y = 0;
  while (__VERIFIER_nondet_int()) y = 1 - y;
  if (y > 1) reach_error();
  return 0;
}
