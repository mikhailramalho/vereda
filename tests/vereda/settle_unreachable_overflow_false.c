// RUN: --overflow-check
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Settling the addition must preserve the branch to checked unreachable.
#ifdef NATIVE
int __VERIFIER_nondet_int(void) { return 5; }
#else
extern int __VERIFIER_nondet_int(void);
#endif
volatile int sink;
int main(void) {
  int x = __VERIFIER_nondet_int();
  if (x > 100 || x < -100)
    return 0;
  sink = x + 1;
  if (x == 5)
    __builtin_unreachable();
  return 0;
}
