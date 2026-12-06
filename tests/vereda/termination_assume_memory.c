// RUN: -m32 --property termination --unwind 1
// RUN: -m64 --property termination --unwind 1
// RUN: -m32 --property termination --unwind 1 -DEARLY_RETURN
// RUN: -m64 --property termination --unwind 1 -DEARLY_RETURN
// EXPECT: ^TRUE$
// EXPECT-NOT: ^UNKNOWN$
// The unsigned loop terminates, and its fixed memory write stays in the
// proof copy rather than being optimized using undefined behaviour.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
#ifdef EARLY_RETURN
  if (n & 1u)
    return 0;
#else
  __VERIFIER_assume((n & 1u) == 0);
#endif
  volatile unsigned cell = 0;
  for (unsigned i = 0; i != n; i += 2)
    cell = i;
  return 0;
}
