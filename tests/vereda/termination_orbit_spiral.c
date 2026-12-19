// RUN: -m32 --property termination --max-k-step 1
// RUN: -m64 --property termination --max-k-step 1
// EXPECT: ^TRUE$
// After 2^31 steps the sign bit flips for every initial pair.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint(), a = __VERIFIER_nondet_uint();
  unsigned b = __VERIFIER_nondet_uint();
  while (x < (1u << 31)) {
    x += a - 1;
    unsigned old = a;
    a = 3 * a - 4 * b;
    b = 4 * old + 3 * b;
  }
}
