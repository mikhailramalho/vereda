long long value(void)
{
  return -9223372036854775807LL - 1;
}

int main(void)
{
  long long x = value();
  __VERIFIER_assert(x != (-9223372036854775807LL - 1)); // target
}
// Imported from ESBMC regression/witnesses_validate/reachsafety-violationwitness/int64_minimum_return_positive
// RUN: -m64 --std c11
// EXPECT: ^VERIFICATION FAILED$
