// RUN: -m32 -DCASE=0 --property termination --max-k-step 2
// RUN: -m64 -DCASE=0 --property termination --max-k-step 2
// RUN: -m32 -DCASE=1 --property termination --max-k-step 2
// RUN: -m64 -DCASE=1 --property termination --max-k-step 2
// RUN: -m32 -DCASE=2 --property termination --max-k-step 2
// RUN: -m64 -DCASE=2 --property termination --max-k-step 2
// RUN: -m32 -DCASE=3 --property termination --max-k-step 2
// RUN: -m64 -DCASE=3 --property termination --max-k-step 2
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern long __VERIFIER_nondet_long(void);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned k = __VERIFIER_nondet_uint();
  long x = __VERIFIER_nondet_long(), y = 0;
  while (k) { y = __VERIFIER_nondet_long(); --k; }
#if CASE == 0
  if (y >= 0) while (x >= 0) x -= y;
#elif CASE == 1
  if (y >= 1) y = 0;
  while (x >= 0) x -= y;
#elif CASE == 2
  if (y >= 1) x = 1;
  while (x >= 0) x -= y;
#else
  unsigned long u = (unsigned long)x;
  if (y >= 1) while (u != ~0UL) u -= (unsigned long)y;
#endif
  return 0;
}
