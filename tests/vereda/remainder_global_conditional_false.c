// From #1747
// RUN: -m32 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$

extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }

static unsigned value = 4294967289u;
static void advance(void) { value += __VERIFIER_nondet_uint() ? 3 : 6; }

int main(void) {
  for (unsigned i = 0; i < 18; i += 6)
    if (__VERIFIER_nondet_uint())
      advance();
  if (value % 3 != 0)
    reach_error();
  return 0;
}
