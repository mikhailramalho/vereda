// RUN: --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_OVERFLOW$
// A safe countdown can expose a loop summary, but its other counter can
// still overflow (the real execution in the ESOP2008 easy2 task).
#ifdef NATIVE
int __VERIFIER_nondet_int(void) { return 16; }
#else
extern int __VERIFIER_nondet_int(void);
#endif
volatile int sink;
int main(void) {
  int x = 2147483640, y = 0;
  int z = __VERIFIER_nondet_int();
  if (z < 0 || z > 16)
    return 0;
  while (z > 0) {
    x = x + 1;
    y = y - 1;
    z = z - 1;
  }
  sink = x + y;
  return 0;
}
