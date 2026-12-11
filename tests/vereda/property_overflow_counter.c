// RUN: --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction
// EXPECT: ^No overflow check is left after IR preparation$
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: ^TRUE$
// A proved increment must expose the nonnegative counter to later checks.
volatile int sink;
int main(void) {
  for (int i = 0; i < 100000; ++i)
    sink = i - 1;
  return 0;
}
