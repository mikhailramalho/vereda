// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^Assumption file \S*trace_assumption_user_rand\.c line [0-9]+ column [0-9]+ function rand thread 0\n  __VERIFIER_assume\(x == 7\);$
// EXPECT-NOT: ^Assumption:
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
__attribute__((noinline)) int rand(void) {
  int x = __VERIFIER_nondet_int();
  __VERIFIER_assume(x == 7);
  return x;
}
int main(void) { __VERIFIER_assert(rand() != 7); }
