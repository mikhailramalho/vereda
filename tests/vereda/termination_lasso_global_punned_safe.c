// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// RUN: -m32 --property termination --unwind 8 --ub-uninit-check
// RUN: -m64 --property termination --unwind 8 --ub-uninit-check
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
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
