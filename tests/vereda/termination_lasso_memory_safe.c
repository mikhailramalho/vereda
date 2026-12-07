// RUN: --property termination --unwind 3
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
int main(void) { volatile unsigned x = 2; while (x) { x = x - 1; } return 0; }
