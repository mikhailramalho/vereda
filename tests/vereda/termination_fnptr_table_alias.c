// RUN: --property termination --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION UNKNOWN: unsupported: call to __vereda_unknown_target
// An integer-derived writer may alias the table even though its address
// does not occur in the writer expression. Do not close the target set.
// The comparison exposes the table's address, so the write may reach it.
extern unsigned long __VERIFIER_nondet_ulong(void);
extern void *__VERIFIER_nondet_pointer(void);
extern int __VERIFIER_nondet_int(void);
static void stop(void) {}
static void (*table[2])(void) = {stop, stop};
int main(void) {
  unsigned long address = __VERIFIER_nondet_ulong();
  if (address != (unsigned long)table)
    return 0;
  void (**alias)(void) = (void (**)(void))address;
  *alias = (void (*)(void))__VERIFIER_nondet_pointer();
  table[__VERIFIER_nondet_int() ? 0 : 1]();
}
