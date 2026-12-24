// A write in a function called through a pointer reaches the comparison.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
static int s;
static void h(void) {
}
static void (*volatile f)(void) = h;
int main(void) {
  while (1) {
    f();
    if (s)
      reach_error();
    s = 0;
  }
}
