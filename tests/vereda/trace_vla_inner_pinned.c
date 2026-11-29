// A VLA whose inner length a condition pins (n == 3): the passes fold the
// allocation to [6 x i32] and leave __vla_expr0's record a salvaged
// DW_OP_LLVM_convert expression (poison with -m32), so the trace has no
// value for the length and the store gives no line. ESBMC 8.8 prints
// z[1][2] = 5 (#311).
// MODE: KNOWNBUG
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
