// Swapped phis are read together.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT-NOT: error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int s;
int main(void) {
  int a = 0, b = 1;
  while (__VERIFIER_nondet_int()) {
    int t = a;
    a = b;
    b = t;
    s = a;
    if (s == 0)
      reach_error();
  }
}
