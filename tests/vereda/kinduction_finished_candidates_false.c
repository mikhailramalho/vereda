// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 16 --max-inductive-step 3
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 16 --max-inductive-step 3
// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 16 --max-inductive-step 0
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 16 --max-inductive-step 0
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT: Dropped finished loop invariant candidate %x.0 in \[0,4\)
// The analysis treats this defined no-op assert as a restriction. The candidate
// holds initially but fails at later headers, including the final exit visit.
// A zero step cap also exercises base rejection without any step rejection.
extern unsigned __VERIFIER_nondet_uint(void);
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
void reach_error(void) { abort(); }
void __VERIFIER_assert(int c) { (void)c; }
int main(void) {
  unsigned s = __VERIFIER_nondet_uint() & 1;
  unsigned x = 0;
  while (x < 7) {
    __VERIFIER_assert(x < 3);
    ++x; s = s * 3 + 1;
  }
  if (s == 5) reach_error();
  unsigned y = 0;
  while (__VERIFIER_nondet_int()) {
    ++y;
    if (y == 12 && x == 7) reach_error();
  }
  return 0;
}
