// RUN: -m32 --max-k-step 1 --termination --prune-const-writes
// RUN: -m64 --max-k-step 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
