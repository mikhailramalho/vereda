// RUN: -m32 --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 8 --property-file %S/properties/unreach-call.prp
// EXPECT: Dropped loop invariant candidate written prefix
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A skipped element refutes the equality but leaves the frame intact.
extern unsigned __VERIFIER_nondet_uint(void);
void reach_error(void) { __builtin_trap(); }

int main(void) {
  unsigned char a[1024] = {7};
  unsigned i = 1;
  while (i < 1024) {
    if (a[0] != 7 || a[i] != 0)
      reach_error();
    a[i] = 42;
    i += 1 + (__VERIFIER_nondet_uint() & 1);
  }
  return 0;
}
