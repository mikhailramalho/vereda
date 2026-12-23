// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp -DBAD_ENTRY
// RUN: -m64 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  unsigned x = 1;
#ifdef BAD_ENTRY
  unsigned active = 1;
#else
  unsigned active = 0;
#endif
  for (unsigned i = 0; i < n; ++i) {
    x++;
    if (i == 4)
      active = 1;
  }
  if (active)
    if (x > n) reach_error();
}
