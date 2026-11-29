// The counterexample names a store into a VLA by the length its dimension
// variable (__vla_expr0) last took on the path: 4, 4 again (the same term,
// not printed), 5, then 4. x is assigned the same value three times, by the
// same term and by another, and shows once. Pins the whole trace (#559).
// RUN: --unwind 5
// EXPECT: ^State 1 file \S*cex_vla_length_steps\.c line 37 function main thread 0\n  k = 5; // 00000000 00000000 00000000 00000101$
// EXPECT: ^State 2 file \S*cex_vla_length_steps\.c line 38 function main thread 0\n  m = 3; // 00000000 00000000 00000000 00000011$
// EXPECT: ^State 3 file \S*cex_vla_length_steps\.c line 41 function main thread 0\n  x = 5; // 00000000 00000000 00000000 00000101$
// EXPECT: ^State 4 file \S*cex_vla_length_steps\.c line 42 function main thread 0\n  s = 0; // 00000000 00000000 00000000 00000000$
// EXPECT: ^State 5 file \S*cex_vla_length_steps\.c line 43 column 17 function main thread 0\n  lens\[0\] = 4; // 00000000 00000000 00000000 00000100$
// EXPECT: ^State 6 file \S*cex_vla_length_steps\.c line 43 column 17 function main thread 0\n  lens\[1\] = 4; // 00000000 00000000 00000000 00000100$
// EXPECT: ^State 7 file \S*cex_vla_length_steps\.c line 43 column 17 function main thread 0\n  lens\[2\] = 5; // 00000000 00000000 00000000 00000101$
// EXPECT: ^State 8 file \S*cex_vla_length_steps\.c line 43 column 17 function main thread 0\n  lens\[3\] = 4; // 00000000 00000000 00000000 00000100$
// EXPECT: ^State 9 file \S*cex_vla_length_steps\.c line 44 function main thread 0\n  i = 0; // 00000000 00000000 00000000 00000000$
// EXPECT: ^State 10 function main thread 0\n  __vla_expr0 = 4; // 00000000 00000000 00000000 00000000 00000000 00000000 00000000 00000100$
// EXPECT: ^State 11 file \S*cex_vla_length_steps\.c line 46 column 13 function main thread 0\n  a\[1\]\[0\] = 5; // 00000000 00000000 00000000 00000101$
// EXPECT: ^State 12 file \S*cex_vla_length_steps\.c line 42 function main thread 0\n  s = 5; // 00000000 00000000 00000000 00000101$
// EXPECT: ^State 13 file \S*cex_vla_length_steps\.c line 44 function main thread 0\n  i = 1; // 00000000 00000000 00000000 00000001$
// EXPECT: ^State 14 file \S*cex_vla_length_steps\.c line 46 column 13 function main thread 0\n  a\[1\]\[1\] = 6; // 00000000 00000000 00000000 00000110$
// EXPECT: ^State 15 file \S*cex_vla_length_steps\.c line 42 function main thread 0\n  s = 11; // 00000000 00000000 00000000 00001011$
// EXPECT: ^State 16 file \S*cex_vla_length_steps\.c line 44 function main thread 0\n  i = 2; // 00000000 00000000 00000000 00000010$
// EXPECT: ^State 17 function main thread 0\n  __vla_expr0 = 5; // 00000000 00000000 00000000 00000000 00000000 00000000 00000000 00000101$
// EXPECT: ^State 18 file \S*cex_vla_length_steps\.c line 46 column 13 function main thread 0\n  a\[1\]\[2\] = 7; // 00000000 00000000 00000000 00000111$
// EXPECT: ^State 19 file \S*cex_vla_length_steps\.c line 42 function main thread 0\n  s = 18; // 00000000 00000000 00000000 00010010$
// EXPECT: ^State 20 file \S*cex_vla_length_steps\.c line 44 function main thread 0\n  i = 3; // 00000000 00000000 00000000 00000011$
// EXPECT: ^State 21 function main thread 0\n  __vla_expr0 = 4; // 00000000 00000000 00000000 00000000 00000000 00000000 00000000 00000100$
// EXPECT: ^State 22 file \S*cex_vla_length_steps\.c line 46 column 13 function main thread 0\n  a\[1\]\[3\] = 8; // 00000000 00000000 00000000 00001000$
// EXPECT: ^State 23 file \S*cex_vla_length_steps\.c line 42 function main thread 0\n  s = 26; // 00000000 00000000 00000000 00011010$
// EXPECT: ^State 24 file \S*cex_vla_length_steps\.c line 44 function main thread 0\n  i = 4; // 00000000 00000000 00000000 00000100$
// EXPECT: ^Violated property:\n  file \S*cex_vla_length_steps\.c line 51 column 3 function main\n  __VERIFIER_assert\n  s \+ x \+ m != 34$
// EXPECT-NOT: ^State 25 
// EXPECT: ^VERIFICATION FAILED$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);

int main(void) {
  int k = __VERIFIER_nondet_int();
  int m = __VERIFIER_nondet_int();
  if (k < 0 || k > 9 || m < 3 || m > 4)
    return 0;
  int x = k;
  int s = 0;
  int lens[4] = {m + 1, m + 1, m + 2, m + 1};
  for (int i = 0; i < 4; ++i) {
    int a[2][lens[i]];
    a[1][i] = k + i;
    s += a[1][i];
    x = k;
  }
  x = k | (k & 1);
  __VERIFIER_assert(s + x + m != 34);
  return 0;
}
