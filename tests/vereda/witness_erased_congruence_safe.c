// RUN: -m32 --k-induction --property unreach-call --max-k-step 4 --witness - --no-scalar-reachability
// RUN: -m64 --k-induction --property unreach-call --max-k-step 4 --witness - --no-scalar-reachability
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: loop_invariant
// EXPECT: % 2ULL
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void) __attribute__((noreturn));
_Noreturn void reach_error(void) { __VERIFIER_error(); }
int main(void) {
  unsigned x = 4294967294u;
  while (__VERIFIER_nondet_uint()) {
    if (x % 2u) reach_error();
    x += 2u;
  }
}
