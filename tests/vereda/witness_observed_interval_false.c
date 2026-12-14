// RUN: -m32 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --witness -
// RUN: -m64 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --witness -
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: loop_invariant
// The body test holds only after the callee overwrites the global.
// The header interval must also include the initial eight.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
unsigned sample = 8;
unsigned *slot = &sample;
static void update(void) {
  *slot = __VERIFIER_nondet_uint() & 7;
}
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    update();
    if (sample > 6)
      reach_error();
  }
}
