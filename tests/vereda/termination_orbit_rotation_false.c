// RUN: -m32 --property termination --max-k-step 1
// RUN: -m64 --property termination --max-k-step 1
// EXPECT: ^(FALSE_TERMINATION|UNKNOWN)$
// EXPECT-NOT: ^TRUE$
// With both offsets zero the even step can skip the only exit.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned x = 0, a = __VERIFIER_nondet_uint(), b = __VERIFIER_nondet_uint();
  while (x != 17) {
    x += a + 2;
    unsigned old = a;
    a = b;
    b = -old;
  }
}
