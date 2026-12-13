// RUN: -m32 --property termination --max-k-step 3
// RUN: -m64 --property termination --max-k-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
// A carry resets every less significant cell. Each earlier component
// can tie while the final component alternates.
int main(void) {
  unsigned cells[4] = {0};
  while (!cells[3]) {
    if (!cells[0]) {
      cells[0] = 1;
    } else {
      cells[0] = 0;
      if (!cells[1]) {
        cells[1] = 1;
      } else {
        cells[1] = 0;
        if (!cells[2]) {
          cells[2] = 1;
        } else {
          cells[2] = 0;
          cells[3] = 1;
        }
      }
    }
  }
  return 0;
}
