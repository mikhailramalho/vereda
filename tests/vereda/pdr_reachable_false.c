// RUN: --k-induction --max-k-step 16 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: Proved by PDR
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
void __VERIFIER_assert(int condition) {
  if (!condition) reach_error();
}
int main(void) {
  unsigned char x = 0;
  while (__VERIFIER_nondet_uint() & 1) {
    x = (x + 1) & 15;
    __VERIFIER_assert(x != 5);
  }
  return 0;
}
