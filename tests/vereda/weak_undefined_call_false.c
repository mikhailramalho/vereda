// An undefined weak function called without a test of its address.
// RUN: -m32 --unwind 1
// EXPECT: dereference failure: NULL pointer
// EXPECT: ^VERIFICATION FAILED$
extern int f(int) __attribute__((weak));
int main(void) { return f(1) & 0; }
