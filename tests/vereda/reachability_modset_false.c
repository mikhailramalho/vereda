// A write by a callee of the callee counts as the callee's.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT-NOT: error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
static int s, t;
static void j(void) {
  s = 1;
}
static void k(void) {
  t = 1;
  j();
}
int main(void) {
  while (1) {
    s = 0;
    k();
    if (s)
      reach_error();
  }
}
