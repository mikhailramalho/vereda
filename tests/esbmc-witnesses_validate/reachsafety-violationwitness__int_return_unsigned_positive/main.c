int value(void)
{
  return 1;
}

int main(void)
{
  int x = value();
  __VERIFIER_assert(x != 1); // target
}
// Imported from ESBMC regression/witnesses_validate/reachsafety-violationwitness/int_return_unsigned_positive
// RUN: -m64 --std c11
// EXPECT: ^VERIFICATION FAILED$
