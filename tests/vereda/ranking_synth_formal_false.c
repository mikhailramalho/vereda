// RUN: -m32 --property termination --max-k-step 3
// RUN: -m64 --property termination --max-k-step 3
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The second write aliases the first and resets it.
void drain(unsigned *a, unsigned i, unsigned j) {
  while (a[i] > 1) {
    --a[i];
    a[j] = 100;
  }
}
int main(void) {
  unsigned a[3] = {7, 100, 101};
  drain(a + 1, 0, 0);
  return 0;
}
