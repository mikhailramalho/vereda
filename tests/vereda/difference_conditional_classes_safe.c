// RUN: -m32 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// RUN: -m64 --property-file %S/properties/unreach-call.prp --k-induction --max-k-step 4
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Loop invariant candidate %b[.]0 [+] -1[*]%a[.]0
// EXPECT: Loop invariant candidate %b[.]0 [+] -1[*]%c[.]0
// EXPECT: Loop invariant candidate %b[.]0 [+] -1[*]%d[.]0
// EXPECT-NOT: Loop invariant candidate %(a|c)[.]0
// Candidate log: six pairs before grouping, three ties after.
// Four counters take the same conditional step, including unsigned wraparound.
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_error(void) __attribute__((noreturn));
void reach_error(void) { __VERIFIER_error(); }
int main(void) {
  unsigned s = __VERIFIER_nondet_uint();
  unsigned a = 0, b = s, c = 3, d = s + 7;
  while (__VERIFIER_nondet_uint()) {
    unsigned step = __VERIFIER_nondet_uint();
    if (__VERIFIER_nondet_uint()) {
      a += step; b += step; c += step; d += step;
    } else {
      a -= 2; b -= 2; c -= 2; d -= 2;
    }
  }
  if (b - a != s || c - b != 3 - s || d - c != s + 4 || d - b != 7)
    reach_error();
  return 0;
}
