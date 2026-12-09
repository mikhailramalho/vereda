// RUN: --property-file %S/properties/unreach-call.prp --k-induction -v
// EXPECT: --max-inductive-step 3
// EXPECT: Proved by k-induction at bound 1
// EXPECT: ^TRUE$
// Under a property file the front end limits the step to the first bounds,
// as ESBMC's SV-COMP wrapper does.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
int main(void) {
  int s = 0;
  while (__VERIFIER_nondet_int()) {
    if (s == 0) s = 1;
    else if (s == 1) s = 2;
    else s = 1;
    if (s == 3) reach_error();
  }
  return 0;
}
