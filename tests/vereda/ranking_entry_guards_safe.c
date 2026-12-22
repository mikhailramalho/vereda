// RUN: -m32 -DCASE=0 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 -DCASE=0 --max-k-step 2 --termination --prune-const-writes
// RUN: -m32 -DCASE=1 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 -DCASE=1 --max-k-step 2 --termination --prune-const-writes
// RUN: -m32 -DCASE=2 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 -DCASE=2 --max-k-step 2 --termination --prune-const-writes
// RUN: -m32 -DCASE=3 --max-k-step 2 --termination --prune-const-writes
// RUN: -m64 -DCASE=3 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
extern long __VERIFIER_nondet_long(void);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned k = __VERIFIER_nondet_uint();
  long x = __VERIFIER_nondet_long(), y = 0;
  while (k) { y = __VERIFIER_nondet_long(); --k; }
#if CASE == 0
  if (y >= 1) while (x >= 0) x -= y;
#elif CASE == 1
  if (1 <= y) while (x >= 0) x -= y;
#elif CASE == 2
  if (y < 1) return 0;
  while (x >= 0) x -= y;
#else
  y = __VERIFIER_nondet_long();
  if (y >= 1) while (x >= 0) x -= y;
#endif
  return 0;
}
