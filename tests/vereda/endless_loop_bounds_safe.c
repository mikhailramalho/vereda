// RUN: --unwind 8 -m64
// RUN: --unwind 8 -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: unwinding assertion
volatile int a[5];
volatile int b[5];
#ifndef NATIVE
extern int __VERIFIER_nondet_int(void);
#else
int __VERIFIER_nondet_int(void) { return 0; }
#endif
int main(void) {
 volatile int *p = __VERIFIER_nondet_int() ? &a[2] : &b[3];
 for (;;) *p = *p + 1u;
}
