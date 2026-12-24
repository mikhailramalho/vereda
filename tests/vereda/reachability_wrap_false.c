// Ranges follow unsigned wrap to the values it can reach.
// RUN: -m32 --incremental-bmc --k-induction --property unreach-call
// RUN: -m64 --incremental-bmc --k-induction --property unreach-call
// EXPECT-NOT: error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
static unsigned char s = 1;
int main(void) {
  while (1) {
    s = (unsigned char)(s + 2);
    if (s == 0 || s == 3)
      if (s < 4)
        if (s != 0)
          reach_error();
  }
}
