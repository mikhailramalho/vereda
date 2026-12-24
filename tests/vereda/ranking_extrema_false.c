// RUN: -m32 --property termination --max-k-step 2
// RUN: -m64 --property termination --max-k-step 2
// RUN: -m32 -DWRAP --property termination --max-k-step 2
// RUN: -m64 -DWRAP --property termination --max-k-step 2
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// The minimum can stutter. At zero the unsigned decrement wraps and
// a reset to zero can keep the loop running forever as well.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint(), y = __VERIFIER_nondet_uint();
  while (x != 1 && y != 1) {
    unsigned step = x < y ? x : y;
#ifdef WRAP
    --step;
#endif
    if (__VERIFIER_nondet_uint()) {
      x = step;
      y = __VERIFIER_nondet_uint();
    } else {
      x = __VERIFIER_nondet_uint();
      y = step;
    }
  }
}
