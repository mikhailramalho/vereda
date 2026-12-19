// RUN: -m32 --property termination --max-k-step 1 -DSTEP=1
// RUN: -m64 --property termination --max-k-step 1 -DSTEP=1
// RUN: -m32 --property termination --max-k-step 1 -DSTEP=2
// RUN: -m64 --property termination --max-k-step 1 -DSTEP=2
// EXPECT: ^(UNKNOWN|FALSE_TERMINATION)$
// EXPECT-NOT: ^TRUE$
// Zero gives UINT_MAX after subtraction. With an even step a counter
// starting at zero skips UINT_MAX and can loop at bound UINT_MAX - 1.
extern unsigned __VERIFIER_nondet_uint(void);
volatile unsigned out;

static void scan(unsigned n) {
  for (unsigned j = 0; j <= n - 1; j += STEP)
    out = j;
}

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (STEP == 2 && !n)
    return 0;
  scan(n);
  return 0;
}
