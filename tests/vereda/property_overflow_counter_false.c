// RUN: --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_OVERFLOW$
// EXPECT-NOT: No overflow check is left
// A positive counter alone does not prove that its increment is safe.
volatile int sink;
int main(void) {
  for (int i = 2147483647; i > 0; ++i)
    sink = i - 1;
  return 0;
}
