float MaxCost = 100;
unsigned char PanelQuant = 4;
float PanelData[4][13];
unsigned char __VERIFIER_nondet_uchar();

int Faux(float cost)
{
  unsigned char PanelChoice;
  PanelChoice = __VERIFIER_nondet_uchar();
  __VERIFIER_assume(PanelChoice <= 3);
  float Ap = PanelData[PanelChoice][0];
  return 0;
}

int main()
{
  float HintCost;
  for(HintCost = 0; HintCost <= MaxCost; HintCost++)
  {
    Faux(HintCost);
  }
  return 0;
}
// Imported from ESBMC regression/incremental-smt/github_31
// RUN: --ub-pointer-check=false --ub-div-by-zero-check=false --solver z3
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Without a bound it is safe: ESBMC (incremental BMC and k-induction) and Vereda agree; its imported failure was only ESBMC's bound.
