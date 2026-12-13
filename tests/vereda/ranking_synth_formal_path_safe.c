// RUN: -m32 --property termination --max-k-step 3
// RUN: -m64 --property termination --max-k-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
// A branch can equate the invariant index to a changing header value.
// The two cells must keep their original addresses across all visits.
void drain(unsigned *a, unsigned i) {
  unsigned j = 0;
  for (;;) {
    if (i == j) {
      if (!a[i])
        break;
      --a[i];
    } else {
      if (!a[i ^ 1])
        break;
      --a[i ^ 1];
    }
    j ^= 1;
  }
}
int main(void) {
  unsigned a[3] = {7, 100, 101};
  drain(a + 1, 0);
  return 0;
}
