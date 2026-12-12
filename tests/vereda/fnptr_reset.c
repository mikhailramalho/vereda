// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// An unrelated work handler cannot run through a reset callback.
extern void *__VERIFIER_nondet_pointer(void);
extern void reach_error(void);
static int locked;
static void reset(_Bool enabled) {
  (void)enabled;
}
void (*reset_hook)(_Bool) = reset;
static void work(void *item) {
  if (item && locked)
    reach_error();
}
void (*work_hook)(void *) = work;

int main(void) {
  reset_hook(0); // keeps the handlers address-taken
  work_hook(0);
  void (*callback)(_Bool) = (void (*)(_Bool))__VERIFIER_nondet_pointer();
  locked = 1;
  callback(1);
  locked = 0;
}

#ifdef VEREDA_NATIVE
void *__VERIFIER_nondet_pointer(void) { return (void *)reset; }
void reach_error(void) { __builtin_trap(); }
#endif
