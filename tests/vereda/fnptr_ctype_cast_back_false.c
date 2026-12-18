// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
// A pointer kept as void (*)(void) is converted back to its type before the call.
extern void *__VERIFIER_nondet_pointer(void);
extern void reach_error(void);
struct s { int x; };
static void f(struct s *v) {
  if (v->x == 1 && 1)
    reach_error();
}
void (*hook)(struct s *) = f;

int main(void) {
  struct s v = {1};
  struct s zero = {0};
  hook(&zero); // keeps f address-taken
  void (*generic)(void) = (void (*)(void))__VERIFIER_nondet_pointer();
  ((void (*)(struct s *))generic)(&v);
}

#ifdef VEREDA_NATIVE
void *__VERIFIER_nondet_pointer(void) { return (void *)f; }
void reach_error(void) { __builtin_trap(); }
#endif
