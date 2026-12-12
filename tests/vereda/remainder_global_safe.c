// RUN: -m32 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 3 --property-file %S/properties/unreach-call.prp
// EXPECT: Loop invariant candidate .* urem 3 in
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$

extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }

static unsigned char value = 1;
static void advance(void) { value += 3; }

int main(void) {
  while (value < 240 && __VERIFIER_nondet_uint())
    advance();
  if (value % 3 != 1)
    reach_error();
  return 0;
}
