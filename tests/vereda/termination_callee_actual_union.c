// RUN: -m64 --incremental-bmc --k-step 2 --max-k-step 3 --termination --prune-const-writes
// RUN: -m32 --incremental-bmc --k-step 2 --max-k-step 3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
__attribute__((noinline)) static void step(int *p) { *p = 0; }
__attribute__((noinline)) static void forward(int *p) { step(p); }
__attribute__((noinline)) static void fill(int *p, int *q, unsigned n) {
  for (unsigned i = 0; i < n; ++i) {
    forward(p); forward(q);
    while (*p || *q) { }
  }
}
int main(void) {
  int a = 7, b = 9;
  unsigned n = __VERIFIER_nondet_uint();
  fill(&a, &a, n); fill(&a, &b, n);
}
