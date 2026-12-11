int main(void)
{
  int *p = 0;
  return *p;
}
// Imported from ESBMC regression/witnesses_validate/memsafety-violationwitness/target_full_expression_column
// RUN: --no-assertions
// EXPECT: ^VERIFICATION FAILED$
