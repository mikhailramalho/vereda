// RUN: -m32 --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^\[INFO\] Candidate input 3 may reach the error; checking it$
// A floating stand-in in a callee controls whether we reach the second
// input. The initial zero trial must leave the later candidates enabled.
extern double standin(void) __asm__("__VERIFIER_nondet_uninitialised.double");
extern double __VERIFIER_nondet_double(void);
extern void reach_error(void);

__attribute__((noinline)) static int enabled(void) {
  return standin() == 3.0;
}

int main(void) {
  if (enabled() && __VERIFIER_nondet_double() == 3.0)
    reach_error();
  return 0;
}
