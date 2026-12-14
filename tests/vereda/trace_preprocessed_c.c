# 1 "original.c"
# 1 "<built-in>"
# 1 "original.c"
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^Assumption file .*trace_preprocessed_c\.c line 13 column 3 function main thread 0\n  __VERIFIER_assume\(x > 0\);$
// EXPECT: ^  file .*trace_preprocessed_c\.c line 14 column [0-9]+ function main$
// EXPECT-NOT: ^(?:State|Assumption).*original\.c
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int), __VERIFIER_assert(int);

int main(void) {
  int x = __VERIFIER_nondet_int();
  __VERIFIER_assume(x > 0);
  __VERIFIER_assert(x == 0);
}
