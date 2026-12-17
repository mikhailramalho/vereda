// RUN: -m32 --k-induction --max-k-step 5 --property unreach-call
// RUN: -m64 --k-induction --max-k-step 5 --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static unsigned callback(unsigned n) {
  if (n == 0) {
    reach_error();
    return 1;
  }
  return 2 * callback(n - 1);
}
int main(void) {
  while (__VERIFIER_nondet_int())
    callback(2);
}
