// RUN: -m32 --property unreach-call --k-induction --max-k-step 513
// RUN: -m64 --property unreach-call --k-induction --max-k-step 513
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The completed prefix must preserve the row outside its write interval.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

int main(void) {
  int a[51][512];
  a[50][511] = 42;
  for (int i = 0; i < 50; ++i)
    for (int j = 0; j < 512; ++j)
      a[i][j] = __VERIFIER_nondet_int();
  int n = __VERIFIER_nondet_int();
  if (n < 0 || n >= 50)
    return 0;
  int x = a[n][511];
  while (__VERIFIER_nondet_int()) {
    if (x != a[n][511] || a[50][511] != 42)
      reach_error();
    n = __VERIFIER_nondet_int();
    if (n < 0 || n >= 50)
      return 0;
    x = a[n][511];
  }
}
