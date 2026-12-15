// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 64
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// The same false proposal must be discarded without losing the real bound:
// resetting at 51 keeps the header value at most 50 on every execution.
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
void __VERIFIER_assert(int condition) { (void)condition; }
int main(void) {
  unsigned i = 0;
  while (__VERIFIER_nondet_uint()) {
    __VERIFIER_assert(i < 3);
    if (i == 51) reach_error();
    if (++i == 51) i = 0;
  }
  return 0;
}
