// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// RUN: -m32 --property termination --unwind 8 --ub-uninit-check
// RUN: -m64 --property termination --unwind 8 --ub-uninit-check
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: ^FALSE_TERMINATION$
unsigned long counter = 1;
unsigned long *cursor = &counter;
int main(void) { while (*cursor) *cursor ^= 2UL; return 0; }
