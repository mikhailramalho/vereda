// RUN: --property termination --unwind 2
// EXPECT: ^TRUE$
// EXPECT-NOT: ^FALSE_TERMINATION$
int main(void) { (void)(1 / 1); while (0) {} return 0; }
