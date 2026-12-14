// RUN: -m32
// RUN: -m64
// RUN: -m64 --show-library-states
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^Assumption file \S*trace_assumption_models\.c line [0-9]+ column [0-9]+ function main thread 0\n  __VERIFIER_assume\(x == 7\);$
// EXPECT-NOT: ^Assumption:
// EXPECT-NOT: ^Assumption[^\n]*function rand
extern int rand(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int main(void) {
  int x = rand();
  __VERIFIER_assume(x == 7);
  __VERIFIER_assert(x != 7);
}
