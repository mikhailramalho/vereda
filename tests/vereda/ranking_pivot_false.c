// RUN: -m32 --property termination --max-k-step 2
// RUN: -m64 --property termination --max-k-step 2
// RUN: -m32 -DRESET --property termination --max-k-step 2
// RUN: -m64 -DRESET --property termination --max-k-step 2
// RUN: -m32 -DWRAP --property termination --max-k-step 2
// RUN: -m64 -DWRAP --property termination --max-k-step 2
// RUN: -m32 -DFRESH --property termination --max-k-step 2
// RUN: -m64 -DFRESH --property termination --max-k-step 2
// EXPECT: ^FALSE_TERMINATION$
// EXPECT-NOT: ^TRUE$
// With pivot UINT_MAX the wrapping update alternates 0 and UINT_MAX-1.
// A changing target can keep a counter oscillating between two values.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
#ifdef FRESH
  for (;;) {
    unsigned pivot = __VERIFIER_nondet_uint();
    if (x == pivot)
      break;
    x = x > pivot ? x - 1 : x + 1;
  }
#else
  unsigned pivot = __VERIFIER_nondet_uint();
  while (x != pivot) {
#ifdef WRAP
    if (x == 0)
      x = ~1u;
    else
      x = x > pivot ? x - 1 : x + 2;
#elif defined(RESET)
    if (__VERIFIER_nondet_uint())
      x = __VERIFIER_nondet_uint();
    else
      x = x > pivot ? x - 1 : x + 1;
#else
    if (__VERIFIER_nondet_uint())
      x = x > pivot ? x - 1 : x + 1;
#endif
  }
#endif
}
