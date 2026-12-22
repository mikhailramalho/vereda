// RUN: -m32 --max-k-step 1 --termination --prune-const-writes
// RUN: -m64 --max-k-step 1 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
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
