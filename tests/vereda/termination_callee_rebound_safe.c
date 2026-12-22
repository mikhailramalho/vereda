// RUN: -m64 --incremental-bmc --k-step 2 --max-k-step 3 --termination --prune-const-writes
// RUN: -m32 --incremental-bmc --k-step 2 --max-k-step 3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
extern unsigned __VERIFIER_nondet_uint(void);
__attribute__((noinline)) static void step(int *p) { *p = 0; }
__attribute__((noinline)) static void indirect(int **slot) {
  int *p = *slot;
  step(p);
}
__attribute__((noinline)) static void fill(int *p, unsigned n) {
  int *slot = p;
  for (unsigned i = 0; i < n; ++i) {
    indirect(&slot);
    while (*p) { }
  }
}
int main(void) { int a = 7; fill(&a, __VERIFIER_nondet_uint()); }
