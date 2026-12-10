// RUN: --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Summarised 1 array loop
// EXPECT-NOT: VERIFICATION FAILED
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assert(int);
int main(void) {
  int a[4] = {(__VERIFIER_nondet_int() & 1) ? 5 : 4, 0, 5, 0};
  int i = 0;
  while (a[i] == 5)
    ++i;
  __VERIFIER_assert(i <= 1);
}
