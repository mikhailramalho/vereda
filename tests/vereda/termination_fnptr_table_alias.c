// RUN: --incremental-bmc --k-induction --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN: call to __vereda_unknown_target
// An integer-derived writer may alias the table even though its address
// does not occur in the writer expression. Do not close the target set.
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void *__VERIFIER_nondet_pointer(void);
extern int __VERIFIER_nondet_int(void);
static void stop(void) {}
static void (*table[2])(void) = {stop, stop};
int main(void) {
  void (**alias)(void) = (void (**)(void))__VERIFIER_nondet_ulong();
  *alias = (void (*)(void))__VERIFIER_nondet_pointer();
  table[__VERIFIER_nondet_int() ? 0 : 1]();
}
