// A write by a callee of the callee counts as the callee's.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
static int s, t;
static void k(void) {
  t = 1;
}
int main(void) {
  while (1) {
    s = 0;
    k();
    if (s)
      reach_error();
    s = 5;
    k();
  }
}
