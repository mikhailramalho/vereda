// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// RUN: -m32 --property termination --unwind 8 --ub-uninit-check
// RUN: -m64 --property termination --unwind 8 --ub-uninit-check
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
unsigned long counters[2] = {1, 2};
int main(void) { while (counters[0] || counters[1]) { counters[0] ^= 1UL; counters[1] ^= 2UL; } return 0; }
