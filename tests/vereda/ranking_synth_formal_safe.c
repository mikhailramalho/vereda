// RUN: -m32 --property termination --max-k-step 3
// RUN: -m64 --property termination --max-k-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
// A second write cannot revive the count, even at an aliasing index.
void drain(unsigned *a, unsigned i, unsigned j) {
  while (a[i] > 1) {
    --a[i];
    a[j] = 1;
  }
}
int main(void) {
  unsigned a[3] = {7, 100, 101};
  drain(a + 1, 0, 1);
  drain(a + 1, 1, 1);
  return 0;
}
