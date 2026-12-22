// RUN: -m32 --termination --prune-const-writes
// RUN: -m64 --termination --prune-const-writes
// RUN: -m32 --termination --prune-const-writes
// RUN: -m64 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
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
