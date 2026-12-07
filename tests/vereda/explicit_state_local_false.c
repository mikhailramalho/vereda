// RUN: -m32 --max-k-step 2
// RUN: -m64 --max-k-step 2
// EXPECT: ^VERIFICATION FAILED\b
// EXPECT: ^Violated property:
// EXPECT-NOT: Explicit-state search exhausted
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_error(void);
int main(void) {
  int state = 0;
  for (;;) {
    int x = __VERIFIER_nondet_int();
    if (x != 7 && x != 9) return 0;
    if (state == 4 && x == 9) __VERIFIER_error();
    if (x == 7) state = 4; else state = 0;
  }
}
