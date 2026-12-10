// RUN: -m32 --k-induction --max-k-step 4 --force-malloc-success --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION UNKNOWN
// EXPECT: Inductive step unavailable: unsupported: a loop write whose base may be null or outside the program
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// malloc cannot fail by choice here, but its size may still not fit: n is
// any unsigned, and 4 * n above PTRDIFF_MAX gives null. Nothing on the path
// bounds n, so the choice stays open and the step still refuses the write.
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
static void check(int cond) {
  if (!cond)
    reach_error();
}
extern void *malloc(__SIZE_TYPE__);

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n <= 1)
    return 0;
  int *a = malloc(sizeof(int) * (__SIZE_TYPE__)n);
  unsigned last = 0;
  for (unsigned i = 0; i < n; i++) {
    a[i] = last;
    last = i;
    check(last < n);
  }
  return 0;
}
