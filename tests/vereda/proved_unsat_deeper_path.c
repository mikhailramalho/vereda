// Incremental BMC caches checks proved to hold (#564). The assertion after the
// loop holds at bounds 1, 2 and 4, where the loop exits with i < 5, and the
// proof is cached at bound 4; it fails only through a sixth iteration, reached
// at bound 8, which the cached proof must not hide. The counterexample takes
// that path, ending with i = 5.
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: line 13 function main thread 0\n  i = 4;[^\n]*\n\nState \d+ file \S* line 13 function main thread 0\n  i = 5;
// EXPECT: ^  FAILED +\[main\.assertion\.\d+\]  line 16
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);

int main(void) {
  int i = 0;
  while (i < 9 && __VERIFIER_nondet_int())
    i++;
  __VERIFIER_assert(i != 5);
  return 0;
}
