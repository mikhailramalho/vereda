// RUN: --property-file %S/properties/termination.prp
// EXPECT: Termination not shown without a walk: SCEV cannot bound the loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// SCEV bounds the loop in main by n, which no bound unwinds, but not the
// search it calls, which the walk unwinds. Past the bound, one iteration
// from any state stands for the iterations left in main's loop (#363), so
// only the search needs unwinding.
extern unsigned __VERIFIER_nondet_uint(void);

static unsigned find(const int *a) {
  unsigned j = 0;
  while (a[j])
    j++;
  return j;
}

int main(void) {
  int a[4] = {1, 2, 0, 3};
  unsigned n = __VERIFIER_nondet_uint(), s = 0;
  for (unsigned i = 0; i < n; i++)
    s += find(a);
  return s + find(a);
}
