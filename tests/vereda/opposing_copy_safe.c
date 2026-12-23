// RUN: -m32 --unwind 1 --property unreach-call
// RUN: -m64 --unwind 1 --property unreach-call
// EXPECT: Summarised
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
int a[512], b[512];
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n <= 0 || n > 512 || n % 2)
    return 0;
  for (int i = 0; i < n; ++i)
    a[i] = __VERIFIER_nondet_int();
  for (int i = 0; i < n / 2; ++i) {
    b[n - i - 1] = a[n - i - 1] ^ 7;
    b[i] = a[i] ^ 3;
  }
  int j = __VERIFIER_nondet_int();
  if (0 <= j && j < n && b[j] != (a[j] ^ (j < n / 2 ? 3 : 7)))
    reach_error();
}
