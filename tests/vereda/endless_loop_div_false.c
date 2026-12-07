// RUN: --unwind 8 -m64
// RUN: --unwind 8 -m32
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED.*division-by-zero
#ifndef NATIVE
extern int __VERIFIER_nondet_int(void);
#else
int __VERIFIER_nondet_int(void) { return 0; }
#endif
volatile unsigned result;
int main(void) {
 unsigned d = __VERIFIER_nondet_int();
 for (;;) result = 42u / d;
}
