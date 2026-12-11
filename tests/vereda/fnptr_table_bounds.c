// RUN: --unwind 3
// EXPECT: ^VERIFICATION FAILED$
// Closing a one-function target set must retain the table-load bounds check.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
static void stop(void) {}
int main(void) {
  void (*table[2])(void) = {stop, stop};
  int i = __VERIFIER_nondet_int();
  __VERIFIER_assume(i == 0 || i == 2);
  table[i]();
}
