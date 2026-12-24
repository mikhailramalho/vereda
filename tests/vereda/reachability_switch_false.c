// A value no case names takes the default.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT-NOT: error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
static int s;
static void step(void) {
  switch (s) {
  case 0:
    s = 2;
    break;
  case 2:
    s = 1;
    break;
  default:
    reach_error();
  }
}
int main(void) {
  while (1)
    step();
}