int main()
{ 
  int a, b; // 4*8 + 4*8 = 64
  { 
    int a, b; // 4*8 + 4*8 = 64
  }
}
// Imported from ESBMC regression/esbmc/40_stack_32_scoped_variables_true
// RUN: -m32
// EXPECT: ^VERIFICATION SUCCESSFUL$
