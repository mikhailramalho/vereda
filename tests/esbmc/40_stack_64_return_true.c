int main() {
  int a; // 8 * 4 = 32
  int b; // 8 * 4 = 32 
  return 0; // Total 32 + 32 + 32 = 96
}
// Imported from ESBMC regression/esbmc/40_stack_64_return_true
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
