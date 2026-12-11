// RUN: --overflow-check
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// An unused call must retain the checked unreachable in its callee.
#ifdef NATIVE
int __VERIFIER_nondet_int(void) { return 5; }
#else
extern int __VERIFIER_nondet_int(void);
#endif
volatile int sink;
static int g(int x) {
  if (x == 5)
    __builtin_unreachable();
  return x;
}
int main(void) {
  int x = __VERIFIER_nondet_int();
  if (x > 100 || x < -100)
    return 0;
  sink = x + 1;
  g(x);
  return 0;
}
