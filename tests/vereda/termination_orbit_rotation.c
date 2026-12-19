// RUN: -m32 --property termination --max-k-step 1
// RUN: -m64 --property termination --max-k-step 1
// EXPECT: ^TRUE$
// An odd stride on the rotating pair is not required. The
// contribution of the two step coordinates cancels after four updates.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint(), a = __VERIFIER_nondet_uint();
  unsigned b = __VERIFIER_nondet_uint();
  while (x < 1000000) {
    x += a + 1;
    unsigned old = a;
    a = b;
    b = -old;
  }
}
