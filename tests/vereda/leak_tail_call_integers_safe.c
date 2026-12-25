// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// No call of count holds a pointer, so the recursion still becomes a loop.
extern int __VERIFIER_nondet_int(void);
static int count(int n, int m) {
  if (n <= 0)
    return m;
  return count(n - 1, m + 1 > 100 ? 0 : m + 1);
}
int main(void) { return count(__VERIFIER_nondet_int(), 0); }
