// RUN: --property termination --unwind 1
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
int main(void) { while (0) {} return 0; }
