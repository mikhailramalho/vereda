// RUN: -m32 --unwind 1 --property unreach-call
// RUN: -m64 --unwind 1 --property unreach-call
// EXPECT: ^\[INFO\] Summarised 1 array loop\(s\)$
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
static void check(int c) { if (!c) reach_error(); }
extern int __VERIFIER_nondet_int(void);

int a[600];
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n > 600)
    return 0;
  for (int i = 1; i <= n / 3; ++i) {
    a[3 * i - 3] = i;
    a[3 * i - 2] = -i;
    if (__VERIFIER_nondet_int())
      a[3 * i - 1] = 1;
    else
      a[3 * i - 1] = 2;
  }
  if (n < 3)
    check(a[0] == 0);
  else {
    int k = 1;
    check(a[3 * k - 3] == k && a[3 * k - 2] == -k);
    check(a[3 * k - 1] == 1 || a[3 * k - 1] == 2);
    if (n < 6)
      check(a[3 * k] == 0);
  }
}
