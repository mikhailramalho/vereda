// An address that leaves the direct uses ends the tracking of a scalar.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
static int s, o;
static void w(int *p) {
  *p = 1;
}
int main(void) {
  while (1) {
    w(&o);
    if (s)
      reach_error();
    s = 0;
  }
}
