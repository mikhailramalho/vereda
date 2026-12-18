// RUN: --property-file %S/properties/no-overflow.prp
// EXPECT: ^VERIFICATION FAILED$
// Settling x + 1 makes y > 100 false, and the passes delete the block with
// the pointer comparison. Its kept-pointer call went with it, and settling
// then read the deleted call.
extern int __VERIFIER_nondet_int(void);
int *p;
int main(void) {
  int x = __VERIFIER_nondet_int();
  if (x > 0 && x < 10) {
    int y = x + 1;
    if (y > 100 && p == 0)
      return 1;
  }
  int z = __VERIFIER_nondet_int();
  return z + 1 > 0;
}
