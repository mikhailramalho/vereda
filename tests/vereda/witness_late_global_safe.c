// A global defined after the loop is not a visible source name there.
// RUN: -m32 --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 4 --witness - --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes --witness-specification=%S/properties/unreach-call.prp
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Loop invariant candidate @later
// EXPECT: type: loop_invariant
// EXPECT-NOT: value: .*later
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static void touch(void);
int main(void) {
  unsigned s = 0;
  while (__VERIFIER_nondet_uint()) {
    touch();
    if (s != 0)
      ++s;
    if (s != 0)
      reach_error();
  }
}
unsigned later = 0;
static void touch(void) {
  if (later != 0)
    ++later;
}
