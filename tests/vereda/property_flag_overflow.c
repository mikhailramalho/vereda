// RUN: --property no-overflow
// RUN: --property=no-overflow
// EXPECT: ^VERIFICATION FAILED$
// --property no-overflow without a property file still adds the overflow
// checks the property file would; without them the run had no check left
// and answered SUCCESSFUL.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int x = __VERIFIER_nondet_int();
  if (x > 0)
    return x + 2147483647;
  return 0;
}
