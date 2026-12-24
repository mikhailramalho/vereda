// The proof needs no solver, so its witness must not start one. Only the
// loop on the single path from entry is annotated; whether the other is
// reached depends on a factorization.
// RUN: -m32 --k-induction --property unreach-call --witness -
// RUN: -m64 --incremental-bmc --property unreach-call --witness -
// EXPECT: Invariant global loads exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: value: "\(s == 0ULL\)"
// EXPECT: function: "count"
// EXPECT-NOT: function: "again"
extern unsigned __VERIFIER_nondet_uint(void);
extern unsigned long long __VERIFIER_nondet_ulonglong(void);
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
static void again(void) {
  while (__VERIFIER_nondet_uint())
    if (s != 0)
      reach_error();
}
int main(void) {
  s = 0;
  count();
  unsigned long long x = __VERIFIER_nondet_ulonglong(), y = __VERIFIER_nondet_ulonglong();
  if (x > 1 && y > 1 && x < 1ull << 32 && y < 1ull << 32 && x * y == 18446743979220271189ull)
    again();
}
