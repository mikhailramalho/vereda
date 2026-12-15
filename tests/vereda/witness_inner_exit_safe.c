// RUN: -m32 --k-induction --max-k-step 4 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp --witness -
// RUN: -m64 --k-induction --max-k-step 4 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp --witness -
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT: value: .*long long\)counter\)
// The final counter has no new debug assignment at the exit; LCSSA copies it.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static void run(unsigned n) {
  unsigned counter = 0;
  while (__VERIFIER_nondet_uint() && counter < 10) ++counter;
  unsigned i = counter, j = n;
  while (i < 300) {
    ++i;
    j += 2;
  }
  if (j - n != 2 * (i - counter)) reach_error();
}
int main(void) { run(__VERIFIER_nondet_uint()); }
