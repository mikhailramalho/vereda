// RUN: -m64 --max-k-step 3 --k-step 2 --termination --prune-const-writes
// RUN: -m32 --max-k-step 3 --k-step 2 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: ^VERIFICATION SUCCESSFUL$

extern unsigned __VERIFIER_nondet_uint(void);
__attribute__((noinline)) static void set(int *p, int v) { *p = v; }
__attribute__((noinline)) static void fill(int *p, int *q, unsigned n) {
  for (unsigned i = 0; i < n; ++i) {
    set(p, 0); set(q, 1);
    while (*p) { }
  }
}
int main(void) {
  int a = 7, b = 9;
  unsigned n = __VERIFIER_nondet_uint();
  fill(&b, &a, n); fill(&a, &a, n);
}
