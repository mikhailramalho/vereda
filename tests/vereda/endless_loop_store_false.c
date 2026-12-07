// RUN: --unwind 8 -m64
// RUN: --unwind 8 -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*array-bounds-violated
volatile int a[2];
int main(void) { int *p = (int *)a; for (;;) *p++ = 1; }
