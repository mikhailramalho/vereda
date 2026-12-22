// RUN: -m32 --unwind 3 --termination --prune-const-writes
// RUN: -m64 --unwind 3 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A stride of four preserves both low bits. The bound can be below
// the initial value, in which case the unsigned counter wraps.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
static void restrict_bound(unsigned n) { __VERIFIER_assume((n & 3u) == 1); }
static unsigned advance(unsigned i) { return i + 4; }
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  restrict_bound(n);
  for (unsigned i = 5; i != n; i = advance(i))
    ;
  return 0;
}
