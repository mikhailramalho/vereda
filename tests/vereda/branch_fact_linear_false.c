// RUN: --k-induction --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// x jumps over y at the switch: 7 + 3 is not 8.
void reach_error(void);

int main(void) {
  int x = 1, y = 8;
  while (x < 20) {
    if (x < 8) {
      x += 3;
    } else {
      x += 2;
      y += 2;
    }
  }
  while (y > 0) {
    x--;
    y--;
  }
  if (x)
    reach_error();
}
