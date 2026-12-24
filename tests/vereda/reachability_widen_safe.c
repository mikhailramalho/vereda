// A few growing joins stay exact.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
static unsigned s;
static void check(void) {
  if (s > 5)
    reach_error();
}
int main(void) {
  while (1) {
    if (s < 5)
      s++;
    check();
  }
}
