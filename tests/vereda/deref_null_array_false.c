// RUN: --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: NULL pointer
// An indexed read through a pointer that may be null fails.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int a[4] = {0};
  int *p = __VERIFIER_nondet_int() ? a : 0;
  int i = __VERIFIER_nondet_int() & 3;
  return p[i];
}
