// RUN: --property termination --unwind 1
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
int main(void) { while (1) {} }
