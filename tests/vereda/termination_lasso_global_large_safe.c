// RUN: -m32 --termination --prune-const-writes
// RUN: -m64 --termination --prune-const-writes
// RUN: -m32 --termination --prune-const-writes
// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
// Collatz from 27 ends after 111 steps, each storing to a 1 MB global. The
// repeated-state proof must compare only the stored byte, not the whole array.
unsigned char a[1 << 20];
int main(void) {
  unsigned x = 27;
  while (x != 1) {
    x = (x & 1) ? 3 * x + 1 : x >> 1;
    a[0] = (unsigned char)x;
  }
  return a[0];
}
