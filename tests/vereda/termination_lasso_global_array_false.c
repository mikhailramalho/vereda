// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// RUN: -m32 --property termination --unwind 8 --ub-uninit-check
// RUN: -m64 --property termination --unwind 8 --ub-uninit-check
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
unsigned long counters[2] = {1, 2};
int main(void) { while (counters[0] || counters[1]) { counters[0] ^= 2UL; counters[1] ^= 1UL; } return 0; }
