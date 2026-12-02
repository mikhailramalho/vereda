// RUN: --unwind 2
// RUN: -m32 --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: \[main\.null-pointer-dereference\.1\] +line 6 +dereference failure: NULL pointer
// A read through a null pointer fails, also when nothing uses the value read.
int main(void) { int *p = 0; int x = *p; (void)x; return 0; }
