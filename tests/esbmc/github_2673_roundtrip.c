int main() {
  int a;
  int b = (int) &a;
  int *c = (int*) b;
  *c = 42;
  return 0;
}
// Imported from ESBMC regression/esbmc/github_2673_roundtrip
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Vereda: unmet EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: KNOWNBUG
// Vereda: verdict FAILED
// A 64-bit address truncated to int and back can be null in Vereda's layout (an address whose low
// 32 bits are 0), so the null check fails *c; in a real run c is not a's address either.
