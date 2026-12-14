// From #1264
// RUN: --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4] = {0, 7, 0, __VERIFIER_nondet_int() | 1};
  int i = 3;
  while (a[i] != 0)
    --i;
  __VERIFIER_assert(i != 2);
}
