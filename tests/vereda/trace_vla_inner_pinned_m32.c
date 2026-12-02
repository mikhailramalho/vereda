// trace_vla_inner_pinned.c on a 32-bit target (-m32), where __vla_expr0's
// record becomes poison: the length still follows from the object's size
// (#573).
// RUN: -m32
// EXPECT: ^  z\[1\]\[2\] = 5;
// EXPECT: ^VERIFICATION FAILED$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);

int main(void) {
  int k = __VERIFIER_nondet_int();
  int n = __VERIFIER_nondet_int();
  if (n != 3)
    return 0;
  int z[2][n];
  z[1][2] = k + 1;
  __VERIFIER_assert(z[1][2] != 5);
  return 0;
}
