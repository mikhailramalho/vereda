// RUN: -m32 --max-k-step 3 --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The high digit can reset too, restoring the complete state.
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
          cells[3] = 0;
        }
      }
    }
  }
  return 0;
}
