// RUN: -m32 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 1
// RUN: -m64 --property-file %S/properties/no-overflow.prp --incremental-bmc --k-induction --max-k-step 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// At most 32000 addends below 65536 keep every partial int total in
// range, even with the addend bound widened to 65536.
extern unsigned short __VERIFIER_nondet_ushort(void);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 1 || n > 32000)
    return 0;
  unsigned short *a = __builtin_malloc(n * sizeof *a);
  if (!a)
    return 0;
  for (int i = 0; i < n; i++)
    a[i] = __VERIFIER_nondet_ushort();
  int sum = 0;
  for (int i = 0; i < n; i++)
    sum = sum + a[i];
  return sum == 7;
}
