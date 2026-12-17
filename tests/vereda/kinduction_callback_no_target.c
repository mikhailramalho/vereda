// RUN: --k-induction --max-k-step 1 --property unreach-call
// EXPECT: No error calls in reachable control flow
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
void unused(void) { reach_error(); }
static unsigned callback(void) {
  return __VERIFIER_nondet_int() ? 1 + callback() : 0;
}
int main(void) {
  while (__VERIFIER_nondet_int())
    callback();
}
