// RUN: -m32 --max-k-step 1 --property unreach-call --witness -
// RUN: -m64 --max-k-step 1 --property unreach-call --witness -
// EXPECT: Summarised 2 array loop
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: no witness
// The failing input scans indices 2 through 6, then matches immediately at 7.
// EXPECT: (value: "true"(\n.*){2}\n +line: 17\n[\s\S]*?){4}value: "false"(\n.*){2}\n +line: 17\n[\s\S]*?value: "false"(\n.*){2}\n +line: 20\n[\s\S]*?type: "target"
// EXPECT-NOT: (type: "branching"[\s\S]*?){7}
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
extern void reach_error(void);

int main(void) {
  int a[] = {0, 1, 2, 3, __VERIFIER_nondet_int(), 5, 0, 0};
  int start = 1 + (__VERIFIER_nondet_int() & 1);
  int i = start;
  while (a[i] != 0)
    ++i;
  int j = 6;
  while (a[++j] != 0) {}
  __VERIFIER_assume((start == 2) & (i == 6) & (j == 7));
  reach_error();
  return 0;
}
