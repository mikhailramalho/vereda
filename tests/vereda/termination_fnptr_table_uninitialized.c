// RUN: --incremental-bmc --k-induction --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN: call to __vereda_unknown_target
// Known stores to only part of a local do not establish a whole-object invariant.
extern int __VERIFIER_nondet_int(void);
static void stop(void) {}
static void other(void) {}
int main(void) {
  void (*table[3])(void);
  table[1] = stop;
  table[2] = other;
  table[__VERIFIER_nondet_int() ? 1 : 2]();
}
