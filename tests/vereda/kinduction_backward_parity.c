// RUN: -m32 --property unreach-call --k-induction --max-k-step 1
// RUN: -m64 --property unreach-call --k-induction --max-k-step 1
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Every input flips an even number of bits. No pair alone implies safety.
extern _Bool __VERIFIER_nondet_bool(void);
extern void reach_error(void);
int main(void) {
  _Bool x = 0, y = 0, z = 0;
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
