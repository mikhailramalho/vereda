// A write in a function called through a pointer reaches the comparison.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT-NOT: error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
static int s;
static void h(void) {
  s = 1;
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
