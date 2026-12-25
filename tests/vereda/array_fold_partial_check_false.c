// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 2
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT: ^VERIFICATION FAILED$
// The unsigned addition can bring the sum near INT_MAX before the checked
// one: the range of the checked addend alone does not bound the total.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  signed char a[4];
  int big = __VERIFIER_nondet_int(), sum = 0;
  for (int i = 0; i < 4; ++i)
    a[i] = (signed char)__VERIFIER_nondet_int();
  for (int i = 0; i < 4; ++i)
    sum = (int)((unsigned)sum + (unsigned)big) + a[i];
  return sum != 0;
}
