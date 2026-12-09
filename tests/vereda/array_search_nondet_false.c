// RUN: --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Summarised 1 array loop
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int a[3] = {__VERIFIER_nondet_int(), __VERIFIER_nondet_int(),
              __VERIFIER_nondet_int()};
  int i = 0;
  while (a[i] != 0)
    ++i;
}
