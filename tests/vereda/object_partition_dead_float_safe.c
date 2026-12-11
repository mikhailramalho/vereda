// RUN: -m32 --property-file %S/properties/unreach-call.prp --dump-smt-too --max-k-step 1
// RUN: -m64 --property-file %S/properties/unreach-call.prp --dump-smt-too --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: \(fp\.
// The symbolic store must still alias the constant read on exactly k == 0.
extern unsigned __VERIFIER_nondet_uint(void);
extern _Bool __VERIFIER_nondet_bool(void);
extern void __VERIFIER_error(void);
#ifdef NATIVE
unsigned __VERIFIER_nondet_uint(void) { return 0; }
_Bool __VERIFIER_nondet_bool(void) { return 1; }
void __VERIFIER_error(void) { __builtin_trap(); }
#endif
void reach_error(void) { __VERIFIER_error(); }

static unsigned state;
static unsigned char flags[4];
static unsigned char *volatile escaped;
void step(void) {
  state = (unsigned)((float)state * 1.125f + (float)__VERIFIER_nondet_uint());
  state *= __VERIFIER_nondet_uint();
}
int main(void) {
  unsigned k = __VERIFIER_nondet_uint() & 3;
  escaped = flags;
  if (__VERIFIER_nondet_bool())
    step();
  flags[k] = 1;
  if (flags[0] != (k == 0))
    reach_error();
  return 0;
}
