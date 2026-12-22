// RUN: -m32 --unsigned-overflow-check --incremental-bmc --k-induction --max-k-step 1 --runtime-checks=false --ub-pointer-check=false --prune-const-writes
// RUN: -m64 --unsigned-overflow-check --incremental-bmc --k-induction --max-k-step 1 --runtime-checks=false --ub-pointer-check=false --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
// Checked unsigned folds: two passes over at most 65535 bytes add up to
// less than 2^25, and the second pass starts from the first one's bound.
extern unsigned char __VERIFIER_nondet_uchar(void);
extern unsigned short __VERIFIER_nondet_ushort(void);
int main(void) {
  unsigned n = __VERIFIER_nondet_ushort();
  unsigned char a[65535];
  for (unsigned i = 0; i < n; i++)
    a[i] = __VERIFIER_nondet_uchar();
  unsigned sum = 0;
  for (unsigned i = 0; i < n; i++)
    sum = sum + a[i];
  for (unsigned i = 0; i < n; i++)
    sum = sum + a[i];
  return sum;
}
