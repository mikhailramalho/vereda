// RUN: -m32 --property termination --unwind 3
// RUN: -m64 --property termination --unwind 3
// EXPECT: ^UNKNOWN$
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (__VERIFIER_nondet_int())
    __VERIFIER_assume(n >= 0 && n % 2 == 0);
  for (int i = 0; i != n; i += 2) {
  }
}
