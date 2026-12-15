// RUN: -m32 --property termination --max-k-step 4
// RUN: -m64 --property termination --max-k-step 4
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The forged pointer can designate cell without being a use of its address.
// A cell's use list alone is therefore insufficient to prove ownership.
extern unsigned long __VERIFIER_nondet_ulong(void);
long cell = 1;
__attribute__((noinline)) static void run(void) {
  *(long *)__VERIFIER_nondet_ulong() = 0;
  long x = 100;
  while (x > 0) x -= cell;
}
int main(void) {
  run();
  return 0;
}
