// RUN: -m32 --unwind 1 --property unreach-call
// RUN: -m64 --unwind 1 --property unreach-call
// EXPECT: ^\[INFO\] Summarised 1 array loop\(s\)$
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
int a[512];
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 512)
    return 0;
  for (int i = n - 2; i >= 0; --i) {
    a[i] = -1;
    a[i + 1] = i;
  }
  int j = __VERIFIER_nondet_int();
  if (0 <= j && j < n && a[j] != (n == 1 ? 0 : j - 1))
    reach_error();
}
