// With pointer checks off, an access past an array is not checked.
// RUN: --ub-pointer-check=false
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  int a[4] = {0};
  unsigned i = __VERIFIER_nondet_uint();
  if (i > 4)
    return 0;
  return a[i];
}
