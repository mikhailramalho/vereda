// RUN: -m32 --max-k-step 2
// RUN: -m64 --max-k-step 2
// EXPECT: ^VERIFICATION FAILED\b
// EXPECT: ^Violated property:
// EXPECT-NOT: Explicit-state search exhausted
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_error(void);
int main(void) { for (;;) {
 int x = __VERIFIER_nondet_int();
 __VERIFIER_assume(x == 7 || x == 9);
 int y = __VERIFIER_nondet_int();
 __VERIFIER_assume(y == 7 || y == 9);
if (x == 7 && y == 9) __VERIFIER_error();
}}
