// RUN: --k-induction --incremental-bmc
// EXPECT: ^VERIFICATION FAILED$
// The arms switch at an odd value, so x stays odd after it.
void reach_error(void);

int main(void) {
  unsigned x = 0;
  while (x < 40) {
    if (x < 11)
      x++;
    else
      x += 2;
  }
  if (x % 2)
    reach_error();
}
