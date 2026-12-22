// RUN: -m64 --max-k-step 2 --termination --prune-const-writes
// RUN: -m32 --max-k-step 2 --termination --prune-const-writes
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// One branch leaves every local as it is, so no candidate may be accepted
// after the kept transitions rejected the others. The walk does not find the
// repeated state within the bound, so the verdict today is UNKNOWN.
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned a = __VERIFIER_nondet_uint(), b = __VERIFIER_nondet_uint();
  unsigned c = __VERIFIER_nondet_uint(), d = __VERIFIER_nondet_uint();
  unsigned x = __VERIFIER_nondet_uint(), y = __VERIFIER_nondet_uint();
  while (x < y) {
    if (__VERIFIER_nondet_int()) continue; else y--;
    unsigned t = a; a = b * 3 + 1; b = c ^ 5; c = d + (x & 7); d = t;
  }
  return (a ^ b ^ c ^ d) == 7;
}
