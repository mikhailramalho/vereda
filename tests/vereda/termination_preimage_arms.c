// RUN: -m32 --property termination --max-k-step 1
// RUN: -m64 --property termination --max-k-step 1
// EXPECT: ^TRUE$
// Both choices force zero when the translated counter is zero.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint(), a = __VERIFIER_nondet_uint();
  while (x) {
    a -= 13;
    unsigned mask = a + 1234567;
    x = __VERIFIER_nondet_uint() ? x & mask : x * mask;
  }
}
