// RUN: -m32 --max-k-step 3 --termination --prune-const-writes
// RUN: -m64 --max-k-step 3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// A branch can equate the invariant index to a changing header value.
// The two cells must keep their original addresses across all visits.
void drain(unsigned *a, unsigned i) {
  unsigned j = 0;
  for (;;) {
    if (i == j) {
      if (!a[i])
        break;
      --a[i];
      a[i ^ 1] = 100;
    } else {
      if (!a[i ^ 1])
        break;
      --a[i ^ 1];
      a[i] = 100;
    }
    j ^= 1;
  }
}
int main(void) {
  unsigned a[3] = {7, 100, 101};
  drain(a + 1, 0);
  return 0;
}
