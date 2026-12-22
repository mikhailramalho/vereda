// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// RUN: -m32 --unwind 8 --termination --prune-const-writes
// RUN: -m64 --unwind 8 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
// The loop reads one byte of the high word of g. The low word cycles with x,
// but the high word grows, so the states never repeat.
unsigned long long g = 0;
int main(void) {
  unsigned x = 0;
  while (((unsigned char *)&g)[4] < 2) {
    x ^= 1;
    g += 0x80000000ULL;
  }
  return (int)x;
}
