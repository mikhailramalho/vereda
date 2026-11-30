// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_REACH$
// EXPECT-NOT: no body for function
// An inline definition without extern (C11 6.7.4p7) emits no function at
// -O0, so the call reaching the error had no body to walk (seq-mthreaded).
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
__inline void check(int x) {
  if (x == 42)
    reach_error();
}
int main(void) {
  check(__VERIFIER_nondet_int());
  return 0;
}
