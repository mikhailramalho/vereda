// Each of two locks keeps its value across calls that leave it alone.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT-NOT: error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
static int a, b;
static void la(void) {
  if (a)
    reach_error();
  a = 1;
}
static void ua(void) {
  if (!a)
    reach_error();
  a = 0;
}
static void lb(void) {
  if (b)
    reach_error();
  b = 1;
}
static void ub(void) {
  if (!b)
    reach_error();
  b = 0;
}
int main(void) {
  while (1) {
    la();
    lb();
    if (__VERIFIER_nondet_int())
      ub();
    ua();
  }
}
