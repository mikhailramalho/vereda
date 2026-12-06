// Under --multi-property, the first model violates the first three assertions
// at once (all say x == 3); the next violates the last assertion only, and its
// counterexample shows that second model's values, not the first one's.
// Pins every counterexample (#559).
// RUN: --multi-property
// EXPECT: ^\[COUNTEREXAMPLE\]\n\nState 1 file \S*cex_multi_property_one_model\.c line 18 function main thread 0\n  x = 3; // 00000000 00000000 00000000 00000011\n\nState 2 file \S*cex_multi_property_one_model\.c line 19 function main thread 0\n  y = 0; // 00000000 00000000 00000000 00000000\n\nState 3 file \S*cex_multi_property_one_model\.c line 23 function main thread 0\n  q = 9; // 00000000 00000000 00000000 00001001\n\nViolated property:\n  file \S*cex_multi_property_one_model\.c line 25 column 3 function main\n  __VERIFIER_assert\n  x != 3$
// EXPECT: ^\[COUNTEREXAMPLE\]\n\nState 1 file \S*cex_multi_property_one_model\.c line 18 function main thread 0\n  x = 3; // 00000000 00000000 00000000 00000011\n\nState 2 file \S*cex_multi_property_one_model\.c line 19 function main thread 0\n  y = 0; // 00000000 00000000 00000000 00000000\n\nState 3 file \S*cex_multi_property_one_model\.c line 23 function main thread 0\n  q = 9; // 00000000 00000000 00000000 00001001\n\nViolated property:\n  file \S*cex_multi_property_one_model\.c line 26 column 3 function main\n  __VERIFIER_assert\n  d != 6$
// EXPECT: ^\[COUNTEREXAMPLE\]\n\nState 1 file \S*cex_multi_property_one_model\.c line 18 function main thread 0\n  x = 3; // 00000000 00000000 00000000 00000011\n\nState 2 file \S*cex_multi_property_one_model\.c line 19 function main thread 0\n  y = 0; // 00000000 00000000 00000000 00000000\n\nState 3 file \S*cex_multi_property_one_model\.c line 23 function main thread 0\n  q = 9; // 00000000 00000000 00000000 00001001\n\nViolated property:\n  file \S*cex_multi_property_one_model\.c line 27 column 3 function main\n  __VERIFIER_assert\n  q != 9$
// EXPECT: ^\[COUNTEREXAMPLE\]\n\nState 1 file \S*cex_multi_property_one_model\.c line 18 function main thread 0\n  x = 9; // 00000000 00000000 00000000 00001001\n\nState 2 file \S*cex_multi_property_one_model\.c line 19 function main thread 0\n  y = 0; // 00000000 00000000 00000000 00000000\n\nState 3 file \S*cex_multi_property_one_model\.c line 23 function main thread 0\n  q = 81; // 00000000 00000000 00000000 01010001\n\nState 4 file \S*cex_multi_property_one_model\.c line 24 function main thread 0\n  t = 9; // 00000000 00000000 00000000 00001001\n\nViolated property:\n  file \S*cex_multi_property_one_model\.c line 28 column 3 function main\n  __VERIFIER_assert\n  x == 3 \|\| t != 9$
// EXPECT: ^Violated property:\n  file \S* line 25 [\s\S]*^Violated property:\n  file \S* line 26 [\s\S]*^Violated property:\n  file \S* line 27 [\s\S]*^Violated property:\n  file \S* line 28 
// EXPECT: \[COUNTEREXAMPLE\][\s\S]*\[COUNTEREXAMPLE\][\s\S]*\[COUNTEREXAMPLE\][\s\S]*\[COUNTEREXAMPLE\]
// EXPECT-NOT: \[COUNTEREXAMPLE\][\s\S]*\[COUNTEREXAMPLE\][\s\S]*\[COUNTEREXAMPLE\][\s\S]*\[COUNTEREXAMPLE\][\s\S]*\[COUNTEREXAMPLE\]
// EXPECT: ^VERIFICATION FAILED$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);

int main(void) {
  int x = __VERIFIER_nondet_int();
  int y = __VERIFIER_nondet_int();
  if (x < 0 || x > 10 || y < 0 || y > 10)
    return 0;
  int d = 2 * x;
  int q = x * x;
  int t = x + y;
  __VERIFIER_assert(x != 3);
  __VERIFIER_assert(d != 6);
  __VERIFIER_assert(q != 9);
  __VERIFIER_assert(x == 3 || t != 9);
  return 0;
}
