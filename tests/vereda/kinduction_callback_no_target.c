// RUN: --k-induction --max-k-step 1 --property unreach-call
// EXPECT: No error calls in reachable control flow
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
void unused(void) { reach_error(); }
static volatile unsigned returns;
static void callback(void) {
  if (__VERIFIER_nondet_int()) {
    callback();
    // Keep the call recursive through tail-call elimination.
    ++returns;
  }
}
int main(void) {
  while (__VERIFIER_nondet_int())
    callback();
}
