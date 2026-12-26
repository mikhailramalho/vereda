// RUN: --k-induction --incremental-bmc --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// y waits for x, then follows it. The second loop needs that at its entry.
void reach_error(void);

int main(void) {
  int x = 0, y = 50000;
  while (x < 1000000) {
    if (x < 50000) {
      x++;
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
