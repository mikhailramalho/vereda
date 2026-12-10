// RUN: -m32 --k-induction --max-k-step 8
// RUN: -m64 --k-induction --max-k-step 8
// The callee leaves its local's address in a global, and iteration 100 reads
// through it after the local has died. A step that took the local for private
// would start from a header state with no such dead object and prove this.
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN)
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// EXPECT-NOT: Proved by k-induction
extern unsigned __VERIFIER_nondet_uint(void);
int *saved;
int sum;
void remember(void) {
  int x = 1;
  if (!saved)
    saved = &x;
  sum = x;
}
int main(void) {
  unsigned n = 0;
  while (__VERIFIER_nondet_uint()) {
    if (n == 100)
      sum += *saved;
    remember();
    ++n;
  }
}
