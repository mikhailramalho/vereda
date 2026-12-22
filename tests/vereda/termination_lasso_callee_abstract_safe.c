// RUN: -m32 --unwind 5 --termination --prune-const-writes
// RUN: -m64 --unwind 5 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^FAILED CHECK: non-termination$
// Havocing the caller phis independently would invent unequal arguments.
extern unsigned __VERIFIER_nondet_uint(void);
static void equal(unsigned a, unsigned b) { while (a != b) {} }
int main(void) {
  unsigned n = __VERIFIER_nondet_uint(), x = 0;
  for (unsigned i = 0; i < n; i = i + 1) {
    equal(i, x);
    x = x + 1;
  }
  return 0;
}
