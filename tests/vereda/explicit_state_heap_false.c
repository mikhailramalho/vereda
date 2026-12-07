// RUN: -m32 --max-k-step 2
// RUN: -m64 --max-k-step 2
// EXPECT: ^VERIFICATION FAILED\b
// EXPECT: ^Violated property:
// EXPECT-NOT: Explicit-state search exhausted
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_error(void);
extern void *malloc(__SIZE_TYPE__);
int main(void) {
 int *p = malloc(sizeof(int));
 if (!p) return 0;
 *p = 0;
 for (;;) { int x = __VERIFIER_nondet_int();
 __VERIFIER_assume(x == 7 || x == 9);
if (*p == 1 && x == 9) __VERIFIER_error();
if (x == 7) *p = 1; else *p = 0;
 }
}
