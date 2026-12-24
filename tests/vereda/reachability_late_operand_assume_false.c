// A comparison made in an earlier block narrows a scalar by the values its
// operands take at every call, not by those of the first.
// RUN: -m32 --property unreach-call --k-induction --max-k-step 12
// RUN: -m64 --property unreach-call --k-induction --max-k-step 12
// EXPECT-NOT: error calls$
// EXPECT: ^VERIFICATION FAILED$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
int ext(void);
static int g;
static void f(int z) {
  int y = __VERIFIER_nondet_int();
  _Bool c = y < z;
  while (__VERIFIER_nondet_int())
    ext();
  g = y;
  __VERIFIER_assume(c);
  if (g > 4)
    reach_error();
  g = 0;
}
int main(void) {
  f(3);
  f(8);
  return 0;
}
