// A VLA's length variable, which clang names __vla_expr0 and marks
// artificial, is no state of the counterexample, as ESBMC shows none; the
// store to the array still is one (#576).
// EXPECT: (?s)^\[COUNTEREXAMPLE\]\n\nState 1 file \S+ line 13 function main thread 0\n  n = [234]; [^\n]*\n\nAssumption file \S+ line 14 column 3 function main thread 0\n  __VERIFIER_assume\(n >= 2 && n <= 4\);\n\nState 2 file \S+ line 16 column 8 function main thread 0\n  z\[1\] = 5; [^\n]*\n\nViolated property:\n  file \S+ line 17 column 3 function main\n
// EXPECT-NOT: __vla_expr
// EXPECT-NOT: ^State 3
// EXPECT: ^VERIFICATION FAILED$
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n >= 2 && n <= 4);
  int z[n];
  z[1] = 5;
  __VERIFIER_assert(z[1] != 5);
  return 0;
}
