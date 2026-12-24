// A later return of the callee reaches callers that already went on.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT-NOT: error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int s, c;
static void step(void) {
  if (c) {
    s = 1;
    return;
  }
  while (__VERIFIER_nondet_int())
    c = 1;
}
int main(void) {
  while (1) {
    step();
    if (s)
      reach_error();
  }
}