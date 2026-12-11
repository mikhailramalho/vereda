// RUN: -m32 --property termination --incremental-bmc --k-induction
// RUN: -m64 --property termination --incremental-bmc --k-induction
// RUN: -DLOCAL_TABLE -m32 --property termination --incremental-bmc --k-induction
// RUN: -DLOCAL_TABLE -m64 --property termination --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A zero-initialized global table filled at runtime, as in cs_stateful-1.
extern int __VERIFIER_nondet_int(void);
#ifndef LOCAL_TABLE
static void (*table[3])(unsigned);
#endif
static void count(unsigned n) { for (unsigned i = 0; i < n; ++i) {} }
static void stop(unsigned n) { (void)n; }
// An address-taken loop outside this table must not enter its termination view.
static void unused(unsigned n) { (void)n; for (;;) {} }
void (*keep_unrelated)(unsigned) = unused;
int main(void) {
#ifdef LOCAL_TABLE
  // Every slot of a runtime-filled local also needs dominating initialization.
  void (*table[3])(unsigned);
  table[0] = stop;
#endif
  table[1] = count;
  table[2] = stop;
  unsigned i = __VERIFIER_nondet_int() ? 1 : 2;
  table[i](3);
}
