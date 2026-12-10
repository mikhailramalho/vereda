// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-inductive-step 3 --max-k-step 240
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-inductive-step 3 --max-k-step 240
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: Inductive step k = (?:[4-9]|[1-9][0-9]+)[ ]
// A completed prefix can retire; the last loop still needs its own step.
extern unsigned __VERIFIER_nondet_uint(void);
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
void reach_error(void) { abort(); }
int main(void) {
  unsigned s = __VERIFIER_nondet_uint() & 1;
  for (unsigned i = 0; i < 200; ++i)
    s = s * 3 + 1;
  if (s == 5) reach_error();
  unsigned x = 0;
  while (__VERIFIER_nondet_int())
    ++x;
  for (unsigned j = 0; j < 2; ++j)
    if (x > 210) reach_error();
  return 0;
}
