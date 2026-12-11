// RUN: --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction
// EXPECT: ^No overflow check is left after IR preparation$
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// InstCombine turns the overflow bit of 2 * i into a range comparison.
volatile int sink;
int main(void) {
  for (int i = 1; i <= 49999; ++i)
    sink = 2 * i - 2;
  return 0;
}
