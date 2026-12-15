// Ordinary guarded rounds keep symbolic claims and an aborting failure path.
// RUN: --property-file %S/properties/unreach-call.prp --no-summarize-array-loops -m32
// RUN: --property-file %S/properties/unreach-call.prp --no-summarize-array-loops -m64
// EXPECT: Checking bound k = 15$
// EXPECT-NOT: Checking bound k = 31$
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^  i = 15;
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);
static void claim(int ok) {
  if (!ok) {
    reach_error();
    __VERIFIER_assume(0);
  }
}
static int round_step(int x, int i) {
  // This square cannot be two; the intermediate claim remains symbolic.
  claim(x * x != 2);
  claim(i != 15 || x != 7);
  return x;
}
int main(void) {
  int x = __VERIFIER_nondet_int();
  int n = __VERIFIER_nondet_int();
  __VERIFIER_assume(x >= 0 && x <= 10);
  __VERIFIER_assume(n >= 0 && n <= 16);
  for (int i = 0; i < 16 && i < n; ++i)
    x = round_step(x, i);
  claim(x <= 10);
  return 0;
}
