// RUN: -m32 --incremental-bmc --k-induction --max-k-step 5 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 5 --property-file %S/properties/unreach-call.prp
// EXPECT: Keeping 1 preserved loop invariant candidates
// EXPECT: ^VERIFICATION FAILED$
// As kinduction_preserved_candidates_safe.c, but four iterations wrap
// value to 0, a multiple of three.

extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }

static unsigned char value = 244u;
static void advance(void) { value += 3; }

int main(void) {
  while (value <= 253u && __VERIFIER_nondet_uint())
    advance();
  if (value % 3 == 0)
    reach_error();
  return 0;
}
