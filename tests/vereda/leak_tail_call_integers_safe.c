// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// No call of last holds a pointer, so the recursion still becomes a loop.
extern int __VERIFIER_nondet_int(void);
static void last(int n) {
  if (n > 0)
    last(n - 1);
}
int main(void) {
  last(__VERIFIER_nondet_int());
  return 0;
}
