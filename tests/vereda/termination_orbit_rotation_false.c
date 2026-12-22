// RUN: -m32 --max-k-step 1 --termination --prune-const-writes
// RUN: -m64 --max-k-step 1 --termination --prune-const-writes
// EXPECT: ^(FAILED CHECK: non-termination|(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding))$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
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
