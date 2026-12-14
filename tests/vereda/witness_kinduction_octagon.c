// RUN: -m32 --k-induction --property unreach-call --max-k-step 4 --witness -
// RUN: -m64 --k-induction --property unreach-call --max-k-step 4 --witness -
// EXPECT: Proved by k-induction at bound 1
// EXPECT: entry_type: "invariant_set"
// EXPECT: value: .*% 2ULL
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
extern void abort(void);
void reach_error(void) { abort(); }
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_uint()) {
    if (x == 101)
      reach_error();
    x = 3 * x + 2;
  }
  return 0;
}
