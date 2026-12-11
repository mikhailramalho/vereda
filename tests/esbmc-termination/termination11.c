extern int __VERIFIER_nondet_int(void);

int main() 
{
  int n = __VERIFIER_nondet_int();
  while (n < 10 ) n++;
  return 0;
}
// Imported from ESBMC regression/termination/termination11
// RUN: --k-induction --property termination
// EXPECT: ^VERIFICATION SUCCESSFUL$
