// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// The loop reads one byte of the high word of g, which flips between 0 and 1.
unsigned long long g = 0;
int main(void) {
  unsigned x = 0;
  while (((unsigned char *)&g)[4] < 2) {
    x ^= 1;
    g ^= 0x100000000ULL;
  }
  return (int)x;
}
