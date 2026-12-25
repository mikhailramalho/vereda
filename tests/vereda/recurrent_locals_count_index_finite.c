// RUN: --property termination --max-k-step 6
// EXPECT: ^VERIFICATION (SUCCESSFUL|UNKNOWN)
// EXPECT-NOT: FALSE_TERMINATION
// The count is tested nowhere, but it decides which element is cleared.
static void add(unsigned *place, unsigned value) { *place += value; }
int main(void) {
  int go[16] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
  unsigned count = 0;
  while (go[13]) {
    go[count & 15] = 0;
    add(&count, 1);
  }
  return 0;
}
