// RUN: -m32 --incremental-bmc --k-induction --max-k-step 5 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 5 --property-file %S/properties/unreach-call.prp
// EXPECT: Dropped loop invariant candidate .* urem 3 in
// EXPECT: ^VERIFICATION FAILED$

extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }

static unsigned char value = 244u;
static void advance(void) { value += 3; }

int main(void) {
  while (value <= 253u && __VERIFIER_nondet_uint())
    advance();
  if (value % 3 != 1)
    reach_error();
  return 0;
}
