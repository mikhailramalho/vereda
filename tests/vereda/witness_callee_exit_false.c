// RUN: -m32 --k-induction --max-k-step 4 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp --witness -
// RUN: -m64 --k-induction --max-k-step 4 --no-summarize-array-loops --property-file %S/properties/unreach-call.prp --witness -
// EXPECT: ^VERIFICATION FAILED$
// Perturb the suffix relation after the same callee-return snapshot.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static unsigned result(unsigned n) { return n + 1; }
static void run(unsigned n) {
  n = result(n);
  unsigned i = n, j = 0;
  while (i < 300) {
    ++i;
    j += 2;
  }
  ++j;
  if (j != 2 * (i - n)) reach_error();
}
int main(void) { run(__VERIFIER_nondet_uint()); }
