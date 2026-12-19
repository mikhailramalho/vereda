// RUN: -m32 --property termination --max-k-step 9
// RUN: -m64 --property termination --max-k-step 9
// EXPECT: ^FALSE_TERMINATION$
// EXPECT: repeated loop-header state
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 3 || n > 6)
    return 0;
  int outer[n];
  {
    short inner[n + 1];
    inner[n] = 1;
    outer[n - 1] = inner[n];
  }
  while (outer[n - 1])
    outer[n - 1] = 1;
  return 0;
}
