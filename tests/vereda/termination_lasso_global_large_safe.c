// RUN: -m32 --property termination
// RUN: -m64 --property termination
// RUN: -m32 --property termination --ub-uninit-check
// RUN: -m64 --property termination --ub-uninit-check
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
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
