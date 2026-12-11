// RUN: -m32 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/no-overflow.prp
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 4 --property-file %S/properties/no-overflow.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT-NOT: Inductive step unavailable
// The pointer slot is invariant, but the callee reloads it inside the loop.
extern int __VERIFIER_nondet_int(void);
extern void *malloc(__SIZE_TYPE__);
static int *buffer;
static void put(int i, int value) { buffer[i] = value; }
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n <= 1 || n >= 100000)
    return 0;
  buffer = malloc(sizeof(int) * (__SIZE_TYPE__)n);
#ifndef UNCHECKED
#ifdef PARTIAL
  if (__VERIFIER_nondet_int())
#endif
  if (!buffer)
    return 0;
#endif
  int value = 1;
  for (int i = 0; i < n; ++i) {
    value = -value;
    put(i, value);
  }
  return 0;
}
