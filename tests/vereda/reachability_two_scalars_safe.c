// Each of two locks keeps its value across calls that leave it alone.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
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
    ub();
    ua();
  }
}
