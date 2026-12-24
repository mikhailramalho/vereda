// RUN: -m32 --property unreach-call --k-induction --max-k-step 2
// RUN: -m64 --property unreach-call --k-induction --max-k-step 2
// EXPECT: ^VERIFICATION FAILED$
// The odd initial parity refutes any even-parity proposal at entry.
extern _Bool __VERIFIER_nondet_bool(void);
extern void reach_error(void);
int main(void) {
  _Bool x = 0, y = 0, z = 1;
  while (1) {
    if (x && y && z)
      reach_error();
    _Bool a = __VERIFIER_nondet_bool();
    _Bool b = __VERIFIER_nondet_bool();
    x ^= a;
    y ^= b;
    z ^= a ^ b;
  }
}
