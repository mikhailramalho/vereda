// RUN: -m64 --max-k-step 2 --termination --prune-const-writes
// RUN: -m32 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: A linear ranking bounds every continuing iteration
// y - x is among the last candidates tried: the transitions that refute the
// earlier ones, kept to reject without the solver, must not refute it.
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned a = __VERIFIER_nondet_uint(), b = __VERIFIER_nondet_uint();
  unsigned c = __VERIFIER_nondet_uint(), d = __VERIFIER_nondet_uint();
  unsigned x = __VERIFIER_nondet_uint(), y = __VERIFIER_nondet_uint();
  while (x < y) {
    if (__VERIFIER_nondet_int()) x++; else y--;
    unsigned t = a; a = b * 3 + 1; b = c ^ 5; c = d + (x & 7); d = t;
  }
  return (a ^ b ^ c ^ d) == 7;
}
