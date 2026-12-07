// RUN: -m32 --property termination
// RUN: -m64 --property termination
// RUN: -m32 --property termination --ub-uninit-check
// RUN: -m64 --property termination --ub-uninit-check
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// The loop flips one byte of a 16 MB global forever. The repeated-state proof
// must compare only the stored byte, not the whole array.
unsigned char a[1 << 24];
int main(void) {
  unsigned char x = 0;
  while (1) {
    a[0] = x;
    x ^= 1;
  }
}
