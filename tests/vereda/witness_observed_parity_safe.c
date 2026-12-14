// RUN: -m32 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --witness -
// RUN: -m64 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --witness -
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT: type: loop_invariant
// EXPECT: value: .*value.*% 2ULL
// EXPECT-NOT: value: .*value <= 2ULL
// The prefix [0,2] stops holding after two updates. Only parity persists.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static unsigned value;
static void advance(void) { value += 2; }
int main(void) {
  while (__VERIFIER_nondet_uint()) {
    if (value % 2)
      reach_error();
    advance();
  }
}
