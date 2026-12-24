// RUN: -m32 --property termination --max-k-step 3
// RUN: -m64 --property termination --max-k-step 3
// EXPECT: ^(FALSE_TERMINATION|UNKNOWN)$
// EXPECT-NOT: ^TRUE$
// Each arm has its own zero preimage. No counter forces both to zero.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned x = 1, a = 5;
  while (x) {
    x = __VERIFIER_nondet_uint() ? (x & a) : (x & ~a);
    a += 7;
  }
}
