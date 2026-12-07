// RUN: --property termination --unwind 4
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
int main(void) { unsigned long x = 7; while (x) { if (x == 7) x = 1; else x ^= 3u; } return 0; }
