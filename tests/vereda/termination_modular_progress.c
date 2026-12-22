// RUN: -m32 --unwind 2 --termination --prune-const-writes
// RUN: -m64 --unwind 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
