// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp -DBAD_ENTRY
// RUN: -m64 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// Reject a relation that fails at entry or on a later transition.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
#ifdef BAD_ENTRY
  unsigned x = n + 1;
#else
  unsigned x = 0;
#endif
  for (unsigned i = 0; i < 8; ++i)
    if (__VERIFIER_nondet_uint()) {
#ifdef BAD_ENTRY
      x = n;
#else
      x = i < 5 ? n : n + 1;
#endif
    }
  if (x > n) reach_error();
}
