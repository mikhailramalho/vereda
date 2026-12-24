// A function without a body writes only what its arguments reach.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
extern void fill(int *);
static int s;
static void check(void) {
  if (s)
    reach_error();
}
int main(void) {
  int x = 0;
  while (1) {
    fill(&x);
    check();
    s = 0;
  }
}