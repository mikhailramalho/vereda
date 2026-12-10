// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 16
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 16
// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 16 --max-inductive-step 3
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 16 --max-inductive-step 3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Kept finished loop invariant candidate %x.0 in \[0,8\)
// EXPECT: Proved by k-induction at bound 1
// The first loop's base-checked x <= 7 makes its abstract exit imply x == 7.
extern unsigned __VERIFIER_nondet_uint(void);
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
void reach_error(void) { abort(); }
int main(void) {
  unsigned s = __VERIFIER_nondet_uint() & 1;
  unsigned x = 0;
  while (x < 7) { ++x; s = s * 3 + 1; }
  if (s == 5) reach_error();
  while (__VERIFIER_nondet_int()) {
    if (x != 7) reach_error();
  }
  return 0;
}
