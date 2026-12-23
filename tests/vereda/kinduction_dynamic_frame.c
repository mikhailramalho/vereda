// RUN: -m32 --incremental-bmc --k-induction --dump-smt-too --max-k-step 1 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --dump-smt-too --max-k-step 1 --property-file %S/properties/unreach-call.prp
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Dumping requires the exact walk and keeps the step under test even
// when a bounded reduction could already prove the final flag.
// Both stores target the same cell. The checker needs the value selected
// for each input, including the branch that overwrites the first store.
extern int __VERIFIER_nondet_int(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  int in[4096], out[4096];
  int ok = 1;
  for (int i = 0; i < 4096; ++i)
    in[i] = __VERIFIER_nondet_int();
  for (int i = 0; i < 4096; ++i) {
    out[i] = 0;
    if (in[i] < 0)
      out[i] = 1;
  }
  for (int i = 0; i < 4096; ++i)
    if (out[i] != (in[i] < 0))
      ok = 0;
  if (!ok)
    reach_error();
}
