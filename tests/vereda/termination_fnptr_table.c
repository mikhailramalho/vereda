// RUN: -m32 --incremental-bmc --k-induction --termination --prune-const-writes
// RUN: -m64 --incremental-bmc --k-induction --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN: no verdict up to bound 384$
// EXPECT-NOT: call to __vereda_unknown_target
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A variable-index load from a local table initialized by a constant copy.
// Resolving the call exposes the nonterminating callee; proving its modular
// recurrence needs a separate termination mechanism (as in flow_funcptr_table).
extern int __VERIFIER_nondet_int(void);
static void stop(unsigned n) { (void)n; }
static void spin(unsigned n) {
  unsigned x = 0;
  while (x != n) x += 2;
}
int main(void) {
  int n = __VERIFIER_nondet_int();
  void (*table[2])(unsigned) = {stop, spin};
  table[n > 7]((unsigned)n);
}
