// RUN: -m32 --property termination --max-k-step 1
// RUN: -m64 --property termination --max-k-step 1
// EXPECT: ^TRUE$
// Every odd stride reaches zero, forcing the next tested register to zero.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  unsigned a = __VERIFIER_nondet_uint();
  while (x) {
    a += 3;
    x &= a;
  }
}
