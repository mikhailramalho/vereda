// RUN: -m32 --property termination --unwind 3
// RUN: -m64 --property termination --unwind 3
// EXPECT: ^TRUE$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
int main(void) {
  int n = __VERIFIER_nondet_int();
  __VERIFIER_assume(n >= 0 && n % 2 == 0);
  for (int i = 0; i != n; i += 2) {
    int m = __VERIFIER_nondet_int();
    __VERIFIER_assume(m >= 0 && m % 2 == 0);
    for (int j = 0; j != m; j += 2) {
    }
  }
}
