// RUN: -m32 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: Inductive step k = 1 holds
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A scan can stop early but cannot advance beyond the sentinel.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);

int main(void) {
  unsigned data[2048];
  for (unsigned i = 0; i < 2048; ++i)
    data[i] = __VERIFIER_nondet_uint();
  unsigned limit = __VERIFIER_nondet_uint() & 2047;
  data[limit] = 0;
  unsigned cursor = 0;
  while (data[cursor])
    ++cursor;
  if (cursor > limit)
    reach_error();
}
