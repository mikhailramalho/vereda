// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// RUN: -m32 --property termination --unwind 8 --ub-uninit-check
// RUN: -m64 --property termination --unwind 8 --ub-uninit-check
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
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
