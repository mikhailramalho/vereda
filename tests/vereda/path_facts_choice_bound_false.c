// RUN:
// EXPECT: ^VERIFICATION FAILED$
// The surviving arm must remain reachable.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);

__attribute__((noinline)) static int state(int x, int y) {
  return x ? 8640 : (y ? 8466 : 8640);
}

int main(void) {
  int x = __VERIFIER_nondet_int();
  int y = __VERIFIER_nondet_int();
  __VERIFIER_assume(state(x, y) < 8513);
  if (!x)
    reach_error();
}
