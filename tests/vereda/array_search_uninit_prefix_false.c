// RUN: --unwind 2 --ub-uninit-check --multi-property
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Summarised 1 array loop
// EXPECT: FAILED.*main.uninitialised-variable.1
// EXPECT-NOT: FAILED.*main.assertion.1
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[3];
  a[0] = __VERIFIER_nondet_int() | 1;
  a[2] = 0;
  int i = 0;
  while (a[i] != 0)
    ++i;
  __VERIFIER_assert(i < 2);
}
