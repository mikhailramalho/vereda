// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// RUN: -m32 --property termination --unwind 8 --ub-uninit-check
// RUN: -m64 --property termination --unwind 8 --ub-uninit-check
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
unsigned long counter = 1, remaining = 3;
int main(void) { while (remaining) { counter ^= 2UL; remaining = remaining - 1UL; } return 0; }
