// RUN: --property termination --unwind 3
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
int main(void) { unsigned long x = 1; while (x) { x ^= 1u; } return 0; }
