// f(0) fixes the branch at line 9, f(x) does not. A validator binds the
// waypoint of f(x)'s visit to the next visit of line 9, f(0)'s, unless that
// visit has a waypoint of its own.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);

int f(int m)
{
  if (m < 10)
    return 0;
  return 1;
}

int main(void)
{
  int x = __VERIFIER_nondet_int();
  int a = f(0);
  int b = f(x);
  if (a + b != 0)
    reach_error();
  return 0;
}
// Imported from ESBMC regression/esbmc/witness_fixed_branch_before_nondet_fail
// RUN: --witness - --property unreach-call
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: (?s)value: "true"\n\s+location:\n\s+file_name: "[^"]*witness_fixed_branch_before_nondet_fail\.c"\n\s+line: 9$.*value: "false"\n\s+location:\n\s+file_name: "[^"]*witness_fixed_branch_before_nondet_fail\.c"\n\s+line: 9$
// Vereda: unmet EXPECT: (?s)value: "true"\n\s+location:\n\s+file_name: "[^"]*witness_fixed_branch_before_nondet_fail\.c"\n\s+line: 9$.*value: "false"\n\s+locati
// MODE: FUTURE
// Vereda: verdict FAILED
