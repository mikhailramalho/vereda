// RUN: -m32 -DLENGTH=0 --property termination --max-k-step 4
// RUN: -m64 -DLENGTH=0 --property termination --max-k-step 4
// RUN: -m32 -DLENGTH=3 --property termination --max-k-step 4
// RUN: -m64 -DLENGTH=3 --property termination --max-k-step 4
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: FALSE_TERMINATION
// A write followed by a read just past the allocation must never
// establish a cycle, even if the index fits the promoted storage.
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n != LENGTH)
    return 0;
  int *a = __builtin_alloca(n * sizeof(int));
  a[n] = 1;
  while (a[n])
    a[n] = 1;
  return 0;
}
