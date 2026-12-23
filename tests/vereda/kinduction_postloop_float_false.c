// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// RUN: -m64 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp -DBAD_ENTRY
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The postcondition can fail at initiation or after a later transition.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int main(void) {
#ifdef BAD_ENTRY
  float x = 9;
#else
  float x = 0;
#endif
  for (int i = 0; i < 8; ++i) {
    if (__VERIFIER_nondet_int())
      x += 1;
  }
  if (x > 4)
    reach_error();
}
