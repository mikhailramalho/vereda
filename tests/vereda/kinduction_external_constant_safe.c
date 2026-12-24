// RUN: -m64 --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp --no-scalar-reachability
// RUN: -m32 --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp --no-scalar-reachability
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Neither a null argument nor a constant byte string reaches mutable memory.
extern void *__VERIFIER_nondet_pointer(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  int (*callback)(const char *, void *) =
      (int (*)(const char *, void *))__VERIFIER_nondet_pointer();
  unsigned state = 0;
  while (__VERIFIER_nondet_uint()) {
    callback("constant", (void *)0);
    if (state > 1)
      reach_error();
    state = state == 0 ? 1 : 0;
  }
}
#ifdef VEREDA_NATIVE
void reach_error(void) { __builtin_trap(); }
static int native_callback(const char *s, void *p) { return s[0] + (p != 0); }
void *__VERIFIER_nondet_pointer(void) { return (void *)native_callback; }
unsigned __VERIFIER_nondet_uint(void) {
  static unsigned calls;
  return calls++ < 16;
}
#endif
