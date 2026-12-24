// Ranges follow unsigned wrap to the values it can reach.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT: exclude all error calls
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
static unsigned char s;
int main(void) {
  while (1) {
    s = (unsigned char)(s + 2);
    if (s > 255)
      reach_error();
    if (s == 4)
      s = 0;
  }
}
