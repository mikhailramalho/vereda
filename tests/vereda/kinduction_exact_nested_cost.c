// RUN: -m32 --property unreach-call --incremental-bmc --k-induction --max-k-step 1 --no-scalar-reachability
// RUN: -m64 --property unreach-call --incremental-bmc --k-induction --max-k-step 1 --no-scalar-reachability
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Each loop is short and the whole nest fits the instruction estimate.
// The first loop preserves parity and the inner update flips it 100 times.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

int main(void) {
  unsigned x = __VERIFIER_nondet_uint(), a = x;
  for (unsigned p = 0; p < 8; ++p)
    a += 2;
  for (unsigned i = 0; i < 10; ++i)
    for (unsigned j = 0; j < 10; ++j)
      a = a * 3 + 1;
  if ((a ^ x) & 1)
    reach_error();
}
