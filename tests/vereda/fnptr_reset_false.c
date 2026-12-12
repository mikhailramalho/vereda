// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
// A matching reset callback can try to take the lock again.
extern void *__VERIFIER_nondet_pointer(void);
extern void reach_error(void);
static int locked;
static void reset(_Bool enabled) {
  if (enabled && locked)
    reach_error();
}
void (*reset_hook)(_Bool) = reset;

int main(void) {
  reset_hook(0); // keeps the handler address-taken
  void (*callback)(_Bool) = (void (*)(_Bool))__VERIFIER_nondet_pointer();
  locked = 1;
  callback(1);
  locked = 0;
}

#ifdef VEREDA_NATIVE
void *__VERIFIER_nondet_pointer(void) { return (void *)reset; }
void reach_error(void) { __builtin_trap(); }
#endif
