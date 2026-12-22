// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
// A second pointer into the array writes the byte the loop tests, so the
// array is not private and no repeated state may be claimed; the loop ends
// after three increments.
int main(void) {
  unsigned a[2] = {1, 1};
  unsigned *p = &a[0];
  unsigned i = 0;
  while (a[1] & 3) {
    p[1]++;
    i ^= 1;
  }
  return 0;
}
