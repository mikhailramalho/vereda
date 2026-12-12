// RUN: -m64 --k-induction --max-k-step 12 --property-file %S/properties/unreach-call.prp
// RUN: -m32 --k-induction --max-k-step 12 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The candidate x - i == n is assumed at each step header. After the first
// iteration f is 1, so the code after the loop, walked last, knows n == 5;
// read under those facts the candidate became x - i == 5 from the second
// iteration on, which hid the error at i == 5 for every other n and proved
// the program at bound 2. The inner loop keeps the step from resuming, so
// each bound walks the step afresh.
extern unsigned __VERIFIER_nondet_uint(void);
extern void abort(void);
void reach_error(void) { abort(); }
int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  unsigned x = n;
  unsigned i = 0;
  unsigned f = 0;
  while (__VERIFIER_nondet_uint()) {
    if (i == 5 && x != 10)
      reach_error();
    for (unsigned j = 0; j < 2; j++)
      ;
    x = x + 1;
    i = i + 1;
    f = 1;
  }
  if (f == 0)
    return 0;
  if (n != 5)
    abort();
  return 0;
}
