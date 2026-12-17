// RUN: -m32 --unsigned-overflow-check --property no-overflow --incremental-bmc --k-induction --max-k-step 4
// RUN: -m64 --unsigned-overflow-check --property no-overflow --incremental-bmc --k-induction --max-k-step 4
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A total that starts 10 below UINT_MAX overflows on the first byte above 10.
extern unsigned char __VERIFIER_nondet_uchar(void);
extern unsigned short __VERIFIER_nondet_ushort(void);
int main(void) {
  unsigned n = __VERIFIER_nondet_ushort();
  unsigned char a[65535];
  for (unsigned i = 0; i < n; i++)
    a[i] = __VERIFIER_nondet_uchar();
  unsigned sum = 4294967295u - 10;
  for (unsigned i = 0; i < n; i++)
    sum = sum + a[i];
  for (unsigned i = 0; i < n; i++)
    sum = sum + a[i];
  return sum;
}
