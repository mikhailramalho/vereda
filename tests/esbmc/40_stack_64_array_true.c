int main() {
  char arr[10]; // alloca 10 * i8 = 80
  return 0;
}
// Imported from ESBMC regression/esbmc/40_stack_64_array_true
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
