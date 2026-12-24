// RUN: -m32 --k-induction --max-k-step 4 --force-malloc-success --property-file %S/properties/unreach-call.prp --no-scalar-reachability
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Even forced allocation success allows null above PTRDIFF_MAX.
// The reachability check concerns the index comparison only.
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
