// RUN: -m32 --property termination --max-k-step 3
// RUN: -m64 --property termination --max-k-step 3
// EXPECT: ^FALSE_TERMINATION$
// The product is always even, so it cannot reach the odd target.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned a = 0;
  while (a * a * a != 1234567)
    a += 1u << 31;
}
