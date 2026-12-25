// RUN: -m32 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 12
// RUN: -m64 --property-file %S/properties/unreach-call.prp --incremental-bmc --k-induction --max-k-step 12
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The first call ends after three iterations at any bound; the second
// call's count is an input. Finishing the first call must not retire the
// loop. The false twin needs six iterations of the second call.
extern int __VERIFIER_nondet_int(void);
extern void abort(void);
void reach_error(void) { abort(); }
unsigned g;
static void count(unsigned n) {
  for (unsigned i = 0; i < n; i++)
    g++;
}
int main(void) {
  unsigned n = __VERIFIER_nondet_int();
  if (n > 6)
    return 0;
  count(3);
  count(n);
  unsigned x = 0;
  while (__VERIFIER_nondet_int()) {
    if (g > 9 || x > 1)
      reach_error();
    x = 1 - x;
  }
  return 0;
}
