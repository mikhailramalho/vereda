// #7971: the GOTO in front of the ASSERT loop head exits past the loop, so a
// havoc placed there never reaches the loop and the inductive step starts from
// the concrete x == 0. Fresh loop exits retain the cut before the bug
// at x == 50, so the step must stay inconclusive.
#include <assert.h>

int __VERIFIER_nondet_int();

int main()
{
  int x = 0;
  if (__VERIFIER_nondet_int())
  {
    x = 7;
    goto out;
  }
  while (__VERIFIER_nondet_int())
  {
    assert(x != 50);
    ++x;
  }
out:
  return 0;
}
// Imported from ESBMC regression/k-induction/github_7971_exit_goto
// RUN: --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION UNKNOWN: no verdict up to bound 5$
// EXPECT: Inductive step k = 5 inconclusive
// EXPECT-NOT: VERIFICATION SUCCESSFUL
