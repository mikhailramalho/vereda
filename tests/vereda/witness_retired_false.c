// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 16 --witness -
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 16 --witness -
// EXPECT: Dropped finished loop invariant candidate %z.0 in \[0,4\)
// EXPECT: Kept finished loop invariant candidate %x.0 in \[0,8\)
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: violation_sequence
// EXPECT-NOT: loop_invariant
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The twelfth iteration fails after the first loop has retired.
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
void reach_error(void) { abort(); }
void __VERIFIER_assert(int c) { (void)c; }

int main(void) {
  unsigned x = 0, z = 0, a = __VERIFIER_nondet_int() & 1;
  while (x < 7) {
    __VERIFIER_assert(z < 3);
    ++z;
    a = a * 3 + 1;
    ++x;
  }
  if (a == 5) reach_error();
  unsigned s = 0;
  while (__VERIFIER_nondet_int()) {
    ++s;
    if (x == 7 && s == 12) reach_error();
  }
  return 0;
}
