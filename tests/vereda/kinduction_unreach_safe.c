// RUN: -m32 --k-induction --property unreach-call --max-k-step 4 --no-scalar-reachability
// RUN: -m64 --k-induction --property unreach-call --max-k-step 4 --no-scalar-reachability
// RUN: -m32 --k-induction --property unreach-call --max-k-step 4 --witness - --no-scalar-reachability
// RUN: -m64 --k-induction --property unreach-call --max-k-step 4 --witness - --no-scalar-reachability
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void) __attribute__((noreturn));
_Noreturn void reach_error(void) { __VERIFIER_error(); }
int main(void) {
  unsigned x = 0;
  while (__VERIFIER_nondet_uint()) {
    if (x % 2) reach_error();
    x += 2;
  }
}
