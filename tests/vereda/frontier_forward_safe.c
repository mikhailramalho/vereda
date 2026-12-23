// RUN: -m32 --unwind 1 --property unreach-call
// RUN: -m64 --unwind 1 --property unreach-call
// EXPECT: ^\[INFO\] Summarised 1 array loop\(s\)$
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
int a[512];
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 0 || n > 512)
    return 0;
  for (int i = 0; i < n; ++i) {
    if (i + 2 < n)
      a[i + 2] = -1;
    a[i] = 3 * i;
  }
  int j = __VERIFIER_nondet_int();
  if (0 <= j && j < n && a[j] != 3 * j)
    reach_error();
}
