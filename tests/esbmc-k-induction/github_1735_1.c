_Bool a = 1;
_Bool b = 0;

int main() {
  goto c;
d:
  b = a;
c:
  b = a;
  a = 0;
  __VERIFIER_assert(b);
  goto d;
}
// Imported from ESBMC regression/k-induction/github_1735_1
// RUN: --k-induction
// EXPECT: ^VERIFICATION FAILED$
