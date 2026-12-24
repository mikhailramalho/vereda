// An uninitialised or unknown stored value is any value.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT-NOT: error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int s;
int main(void) {
  int x[2];
  x[0] = __VERIFIER_nondet_int();
  while (1) {
    s = x[0];
    if (s)
      reach_error();
    s = 0;
  }
}
