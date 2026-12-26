// RUN: --k-induction --incremental-bmc --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// x is even from the visit where the second arm takes over.
void reach_error(void);

int main(void) {
  unsigned x = 0;
  while (x < 100000000) {
    if (x < 10000000)
      x++;
    else
      x += 2;
  }
  if (x % 2)
    reach_error();
}
