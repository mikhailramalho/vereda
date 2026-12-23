// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-inductive-step 3 --max-k-step 240
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-inductive-step 3 --max-k-step 240
// EXPECT-NOT: Inductive step k = (?:[4-9]|[1-9][0-9]+)[ ]
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Loop [01] finished by base case
// EXPECT: Proved by k-induction at bound 201
extern unsigned __VERIFIER_nondet_uint(void);
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
void reach_error(void) { abort(); }
void check(int c) { if (!c) reach_error(); }

int main(void) {
  unsigned s = __VERIFIER_nondet_uint() & 1;
  // Needs all 200 iterations: s ends at 1434212432 or 7670001. The check in
  // the body keeps the loop cut at the bound, where its folded exit test
  // would let it run to the end at bound 1 (#1325). The shift keeps the check
  // symbolic: an equality on s itself folds back through the odd multiplier
  // to s's first value.
  for (unsigned i = 0; i < 200; i++) {
    s = s * 3 + 1;
    check((s ^ (s >> 7)) != 5);
  }
  check(s != 5);
  int y = 0;
  while (__VERIFIER_nondet_int()) // y in [0,1]: a step at k = 1 holds
    y = 1 - y;
  check(y == 0 || y == 1);
  return 0;
}
