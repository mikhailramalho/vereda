// RUN: -m32 --k-induction --max-k-step 5
// RUN: -m64 --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_error(void);
int x, y = 1;
__attribute__((noinline)) void update(void) {
  while (__VERIFIER_nondet_int()) {
    if (__VERIFIER_nondet_int()) {
      x = 2;
      y = 3;
    }
  }
}
int main(void) {
  while (__VERIFIER_nondet_int()) {
    update();
    if (x == 2) y = 1;
    if (__VERIFIER_nondet_int() && x + 1 != y)
      __VERIFIER_error();
  }
}
