// An address that leaves the direct uses ends the tracking of a scalar.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT-NOT: error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int s;
static void w(int *p) {
  *p = 1;
}
int main(void) {
  while (1) {
    w(__VERIFIER_nondet_int() ? &s : &s);
    if (s)
      reach_error();
    s = 0;
  }
}
