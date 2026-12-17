// RUN: --k-induction --property unreach-call
// EXPECT: No reachable error calls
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
