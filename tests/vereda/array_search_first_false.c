// RUN: --unwind 2
// RUN: -m32 --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Summarised 1 array loop
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4] = {__VERIFIER_nondet_int() | 1, 0, 7, 0};
  int i = 0;
  while (a[i] != 0)
    ++i;
  __VERIFIER_assert(i != 1);
}
