int main(void)
{
  int *p = 0;
  return *p;
}
// Imported from ESBMC regression/witnesses_validate/memsafety-violationwitness/target_full_expression_column
// Needs: --validate-violation-witness --witness witness.yml
// RUN: --no-assertions --validate-violation-witness --witness witness.yml
// MODE: FUTURE
// EXPECT: ^VERIFICATION FAILED$
// Vereda: verdict none
