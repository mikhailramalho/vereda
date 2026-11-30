// RUN: --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: NULL pointer
// A write through a null pointer fails.
int main(void) { int *p = 0; *p = 1; return 0; }
