// RUN: -m32 -DSPILL --property termination --max-k-step 4
// RUN: -m64 -DSPILL --property termination --max-k-step 4
// RUN: -m32 --property termination --max-k-step 4
// RUN: -m64 --property termination --max-k-step 4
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
