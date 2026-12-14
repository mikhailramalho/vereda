int __VERIFIER_nondet_int();

int main()
{
  int x=__VERIFIER_nondet_int();
  int *p = &x;
 
  while(x<100) {
   (*p)++;
  }                       
    
  return 0;
}

// Imported from ESBMC regression/k-induction-parallel/terminator_01
// RUN: --k-induction-parallel
// EXPECT: ^VERIFICATION SUCCESSFUL$
