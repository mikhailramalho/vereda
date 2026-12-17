// Export the callee's loop input even when the initializer differs.
// RUN: -m32 --k-induction --max-k-step 1 --property unreach-call --witness -
// RUN: -m64 --incremental-bmc --max-k-step 1 --property unreach-call --witness -
// EXPECT: Invariant global loads exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: entry_type: "invariant_set"
// EXPECT: value: "\(s == 0ULL\)"
// EXPECT: function: "count"
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static unsigned s = 42;
static void count(void) {
  while (__VERIFIER_nondet_uint()) {
    if (s != 0)
      ++s;
    if (s != 0)
      reach_error();
  }
}
int main(void) {
  s = 0;
  count();
}
