/* The invariant spells its operand behind a `?:`, so the frontend puts a join
 * label between count_to's call and the marker. The extractor still hoists that
 * call, so the dependency scan has to see it too: it takes every call ahead of
 * a marker in the function rather than re-deriving the extractor's rule. */
static unsigned int count_to(unsigned int n)
{
  unsigned int i = 0;
  unsigned int s = 0;
  while (i < n)
  {
    s = s + 1;
    i = i + 1;
  }
  return s;
}

int main(void)
{
  unsigned int i = 0;

  __ESBMC_loop_invariant(i <= 4);
  __ESBMC_loop_invariant((i <= 4) ? (count_to(4) == 4) : 0);
  while (i < 4)
    i++;

  __VERIFIER_assert(i == 4); // end
  return 0;
}
// Imported from ESBMC regression/esbmc/synth_loop_invariant_calleeinv_ternary
// Needs: __ESBMC_loop_invariant
// Needs: --synthesise-loop-invariants
// RUN: --synthesise-loop-invariants --multi-property
// EXPECT: \A(?![\s\S]*Synthesised loop invariants)[\s\S]*\Z
// EXPECT: ^  SUCCESS      \[main\.assertion\.1\]  line +23  loop invariant base case \[\(_Bool\)tmp\$2\]$
// EXPECT: ^  SUCCESS      \[main\.assertion\.2\]  line +23  loop invariant base case \[i <= 4\]$
// EXPECT: ^VERIFICATION SUCCESSFUL$
// MODE: FUTURE
