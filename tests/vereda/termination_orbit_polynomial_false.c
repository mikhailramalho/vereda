// RUN: -m32 --max-k-step 1 --termination --prune-const-writes
// RUN: -m64 --max-k-step 1 --termination --prune-const-writes
// EXPECT: ^(FAILED CHECK: non-termination|(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding))$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$
// A limit of UINT_MAX admits every residue.
extern unsigned __VERIFIER_nondet_uint(void);
int main(void) {
  unsigned x = __VERIFIER_nondet_uint();
  unsigned limit = __VERIFIER_nondet_uint();
  while (x * x * x <= limit)
    x += 3;
}
