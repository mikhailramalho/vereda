// RUN: --unwind 8 -m64
// RUN: --unwind 8 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: unwinding assertion
int main(void) { volatile unsigned a[3] = {0}; for (;;) a[1]++; }
