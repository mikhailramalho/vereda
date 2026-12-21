// Preserve calls, nondeterministic values, memory and the trace across bounds.
// RUN: --no-summarize-array-loops --incremental-bmc --max-k-step 20
// EXPECT: \[PROGRESS\] Resuming main
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern int __VERIFIER_nondet_int(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
int a[12], b[12];
__attribute__((noinline)) int value(void) {
  volatile int result = __VERIFIER_nondet_int();
  return result;
}
int main(void) {
  unsigned count = __VERIFIER_nondet_uint();
  __VERIFIER_assume(count <= 4);
  for (unsigned i = 0; i < count; ++i)
    a[i] = value() & 255;
  __VERIFIER_assume(count == 4);
  for (int i = 0; i < 12; ++i) {
    b[i] = a[i % 4] + i;
    __VERIFIER_assert(b[i] >= i);
  }
  for (int i = 0; i < 12; ++i)
    __VERIFIER_assert(b[i] == a[i % 4] + i);
  __VERIFIER_assert(b[11] >= 11);
}
