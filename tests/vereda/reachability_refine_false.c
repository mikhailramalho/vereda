// A branch narrows the scalar only until the next write.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT-NOT: error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int s;
static void k(void) {
  s = 0;
}
int main(void) {
  while (1) {
    s = __VERIFIER_nondet_int();
    if (s != 0) {
      k();
      if (s == 0)
        reach_error();
    }
  }
}
