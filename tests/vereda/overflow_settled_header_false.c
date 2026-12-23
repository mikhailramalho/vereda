// RUN: -m32 --property no-overflow --ub-signed-overflow-check --unwind 1
// RUN: -m64 --property no-overflow --ub-signed-overflow-check --unwind 1
// EXPECT: Summarised 1 array loop
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: unwinding assertion loop
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 7) return 0;
  int a[n];
  for (int i = 1; i <= n / 7; ++i)
    a[i] = 8 * i;
  return 0;
}
