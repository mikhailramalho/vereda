// RUN: -m32 --k-induction --property unreach-call --max-k-step 4 --witness -
// RUN: -m64 --k-induction --property unreach-call --max-k-step 4 --witness -
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: violation_sequence
// EXPECT-NOT: loop_invariant
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void) __attribute__((noreturn));
_Noreturn void reach_error(void) { __VERIFIER_error(); }
int main(void) {
  unsigned x = 4294967294u;
  while (__VERIFIER_nondet_uint()) {
    if (x % 2u) reach_error();
    x += 1u;
  }
}
