// RUN: --k-induction --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// x % 4 is 2 above 220 until x wraps to 2 and climbs back to 221.
void reach_error(void);

int main(void) {
  unsigned char x = 201;
  for (unsigned n = 0; n < 100; n++) {
    if (x < 221)
      x += 3;
    else
      x += 4;
    if (x >= 221 && x % 4 != 2)
      reach_error();
  }
}
