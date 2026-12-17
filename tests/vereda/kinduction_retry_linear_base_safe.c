// RUN: -m32 --incremental-bmc --k-induction --property-file %S/properties/unreach-call.prp
// EXPECT: ^TRUE$
// EXPECT: Checking base bound k = 5 between inductive retries
// The step needs several inner-transition retries at depth one (nested6 from
// sv-benchmarks). Each retry grows the base by one k-step, not a doubling,
// so the base stays cheap while the step finds the three loops' relations.
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);

int main(void) {
  int i, j, k = __VERIFIER_nondet_int(), n = __VERIFIER_nondet_int();
  if (!(n < 1000000) || k != n)
    return 0;
  for (i = 0; i < n; i++)
    for (j = 2 * i; j < n; j++)
      if (__VERIFIER_nondet_int()) {
        for (k = j; k < n; k++)
          if (k < 2 * i)
            reach_error();
      } else if (k != n)
        reach_error();
  return 0;
}
