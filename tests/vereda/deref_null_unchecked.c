// RUN: --unwind 2 --ub-pointer-check=false
// EXPECT: ^VERIFICATION SUCCESSFUL$
// With pointer checks off, a null dereference is not checked.
int main(void) { int *p = 0; *p = 1; return 0; }
