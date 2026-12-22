// RUN: -m32 --incremental-bmc --k-induction --max-k-step 5 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 5 --property-file %S/properties/unreach-call.prp
// EXPECT: Keeping 1 preserved loop invariant candidates\n(.*\n)*.*Dropped unsigned entry bound on value
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT-NOT: VERIFICATION FAILED
// The step at bound two proposes an entry bound on value and keeps the
// candidate it proved. The next walk refutes that bound, which must clear
// the kept proof. Safe: value is 244 to 253 or a multiple of three after
// it wraps, never 2 mod 3. No proof is found up to bound five.

extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }

static unsigned char value = 244u;
static void advance(void) { value += 3; }

int main(void) {
  while (value <= 253u && __VERIFIER_nondet_uint())
    advance();
  if (value % 3 == 2)
    reach_error();
  return 0;
}
