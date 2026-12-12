// RUN: -m32 --incremental-bmc --k-induction --max-k-step 16 --property-file %S/properties/no-overflow.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 16 --property-file %S/properties/no-overflow.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: Deferring inductive step while finite base unwinding remains
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// The checked allocation does not justify ignoring the sixth iteration.
extern void *malloc(__SIZE_TYPE__);
extern int __VERIFIER_nondet_int(void);
static int *buffer;
static void put(int i, int value) { buffer[i] = value; }
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n <= 1 || n >= 100000)
    return 0;
  buffer = malloc(sizeof(int) * (__SIZE_TYPE__)n);
  if (!buffer)
    return 0;
  int value = __INT_MAX__ - 5;
  for (int i = 0; i < n && __VERIFIER_nondet_int(); ++i) {
    ++value;
    put(i, value);
  }
  return 0;
}
