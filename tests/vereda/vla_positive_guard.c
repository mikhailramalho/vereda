// RUN: --unwind 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int() % 8;
  if (n <= 0) return 0;
  int a[n];
  return sizeof(a) > 0 ? 0 : 1;
}
