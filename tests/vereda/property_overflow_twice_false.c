// RUN: --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_OVERFLOW$
// EXPECT-NOT: No overflow check is left
// The first doubled counter really overflows; its check must survive.
volatile int sink;
int main(void) {
  for (int i = 1073741824; i < 1073741826; ++i)
    sink = 2 * i;
  return 0;
}
