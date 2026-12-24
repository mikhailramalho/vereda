// A function without a body writes only what its arguments reach.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT-NOT: error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern void fill(int *);
static int s;
static void check(void) {
  if (s)
    reach_error();
}
int main(void) {
  while (1) {
    fill(&s);
    check();
    s = 0;
  }
}