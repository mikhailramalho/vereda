// RUN: -m32 --property termination --max-k-step 1
// RUN: -m64 --property termination --max-k-step 1
// EXPECT: ^TRUE$
// The current counter, before its update, eventually forces all low bits.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned long long x = __VERIFIER_nondet_uint();
  unsigned a = __VERIFIER_nondet_uint();
  while (x < 0xffffffffu) {
    x |= a;
    a -= 5;
  }
}
