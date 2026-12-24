// RUN: -m32 --property termination --max-k-step 1
// RUN: -m64 --property termination --max-k-step 1
// EXPECT: ^TRUE$
// Only the counter value 0x13579bdf forces the update to zero.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint(), a = __VERIFIER_nondet_uint();
  while (x) {
    x &= a ^ 0x13579bdfu;
    a += 7;
  }
}
