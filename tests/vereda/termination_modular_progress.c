// RUN: -m32 --property termination --unwind 2
// RUN: -m64 --property termination --unwind 2
// EXPECT: ^TRUE$
// The optional increment cannot skip the equality exit.
extern unsigned __VERIFIER_nondet_uint();
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  unsigned x = __VERIFIER_nondet_uint();
  while (++x != n) {
    if (__VERIFIER_nondet_uint() && ++x == n)
      break;
  }
}
