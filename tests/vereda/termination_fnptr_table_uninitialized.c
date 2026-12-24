// RUN: --property termination --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Known stores to only part of a local do not establish a whole-object invariant,
// so the unknown target stays in the program. The walk shows that no run
// calls it, as both elements the index can name are written.
extern int __VERIFIER_nondet_int(void);
static void stop(void) {}
static void other(void) {}
int main(void) {
  void (*table[3])(void);
  table[1] = stop;
  table[2] = other;
  table[__VERIFIER_nondet_int() ? 1 : 2]();
}
