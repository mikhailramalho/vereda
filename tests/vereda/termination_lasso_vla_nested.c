// RUN: -m32 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 --max-k-step 9 --termination --prune-const-writes
// EXPECT: ^FAILED CHECK: non-termination$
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
