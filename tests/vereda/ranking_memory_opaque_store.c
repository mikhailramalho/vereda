// RUN: -m32 -DSPILL --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 -DSPILL --max-k-step 4 --termination --prune-const-writes
// RUN: -m32 --max-k-step 4 --termination --prune-const-writes
// RUN: -m64 --max-k-step 4 --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The forged pointer can designate cell without being a use of its address.
// A cell's use list alone is therefore insufficient to prove ownership.
extern unsigned long __VERIFIER_nondet_ulong(void);
long cell = 1;
long *slot;
__attribute__((noinline)) static void run(void) {
#ifdef SPILL
  *slot = 0;
#else
  *(long *)__VERIFIER_nondet_ulong() = 0;
#endif
  long x = 100;
  while (x > 0) x -= cell;
}
int main(void) {
#ifdef SPILL
  slot = (long *)__VERIFIER_nondet_ulong();
#endif
  run();
  return 0;
}
