// RUN: --incremental-bmc --k-induction --termination --prune-const-writes
// EXPECT: ^VERIFICATION UNKNOWN: call to __vereda_unknown_target
// The table address crosses a call boundary. Even a defined external
// function is refused; following its parameter would need another analysis.
extern void *__VERIFIER_nondet_pointer(void);
extern int __VERIFIER_nondet_int(void);
static void stop(void) {}
void replace(void (**table)(void)) {
  table[0] = (void (*)(void))__VERIFIER_nondet_pointer();
}
int main(void) {
  void (*table[2])(void) = {stop, stop};
  replace(table);
  table[__VERIFIER_nondet_int() ? 0 : 1]();
}
