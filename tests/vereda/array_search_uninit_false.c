// RUN: --unwind 2 --ub-uninit-check
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Summarised 1 array loop
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int a[4];
  a[0] = __VERIFIER_nondet_int() | 1;
  a[2] = 0;
  a[3] = 0;
  int i = 0;
  while (a[i] != 0)
    ++i;
}
