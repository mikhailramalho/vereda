// RUN:
// EXPECT: ^VERIFICATION FAILED$
// The second alternative permits x == 7 and y == 10.
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);
__attribute__((noinline)) static int allowed(int x, int y) {
  return (x < 5 && y < 3) || (x < 8 && y > 9);
}
int main(void) {
  int x = __VERIFIER_nondet_int();
  int y = __VERIFIER_nondet_int();
  __VERIFIER_assume(allowed(x, y));
  if (x == 7 && y == 10)
    reach_error();
}
