// A switch keeps only the cases its value can take.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
static int s;
static void step(void) {
  switch (s) {
  case 0:
    s = 1;
    break;
  case 1:
    s = 0;
    break;
  case 2:
    reach_error();
  }
}
int main(void) {
  while (1)
    step();
}