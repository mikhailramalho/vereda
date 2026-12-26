// Rejected loop shapes alongside the supported array summaries.
int __VERIFIER_nondet_int();
extern void __VERIFIER_assert(int);
void g(void) {}
int a[10], b[10];
int main()
{
  int n = __VERIFIER_nondet_int();
  int i = 0;
  // The latch test gives this loop an exact count as well.
  do { a[i] = 1; i++; } while (i < 10);
  for (int k = 10; k > 0; k--) a[k - 1] = 2;
  for (float f = 0; f < 3; f++) a[0] = 3;
  i = 0; while (i < 3) { i++; g(); }
  for (int k = 0; k < 10; k++) { if (k == 5) break; a[k] = 5; }
  for (int k = 0; k < 10; k++) { a[k] = 6; b[k] = 6; }
  int *p = b;
  for (int k = 0; k < 10; k++) a[k] = p[k];
  for (int k = 0; k < a[0]; k++) a[k] = 7;
  if (n) goto in;
  for (i = 0; i < 10; i++) { in: b[i] = 8; }
  for (long k = 0; k < 10; k++) a[k] = 9;
  __VERIFIER_assert(a[3] == 7); // a[3]
  return 0;
}
// Imported from ESBMC regression/esbmc/array_loop_summary_rejected_fail
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^\[INFO\] Summarised 4 array loop\(s\)$
