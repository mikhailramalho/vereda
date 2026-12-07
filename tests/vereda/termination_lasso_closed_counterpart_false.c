// RUN: -m32 --property termination --unwind 8
// RUN: -m64 --property termination --unwind 8
// EXPECT: ^FALSE_TERMINATION$
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  if (x != 3) return 0;
  while (x) x ^= 2u;
  return 0;
}
