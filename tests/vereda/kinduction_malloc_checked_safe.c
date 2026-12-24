// RUN: -m32 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --no-scalar-reachability
// RUN: -m64 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --no-scalar-reachability
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT-NOT: Inductive step unavailable
// The loop writes through malloc's result, which fill tested against null.
// malloc is also null where the size does not fit the address space, a test
// that n < 100000 folds without adding it to the path's guard; the step's
// pre-state takes the arm the path's facts pick and havocs the one object,
// where it refused the write as one whose base may be null (#1411,
// SV-COMP's array-tiling).
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static void check(int cond) {
  if (!cond)
    reach_error();
}
extern void abort(void);
extern void *malloc(__SIZE_TYPE__);

static int *fill(int n) {
  int *a = malloc(sizeof(int) * (__SIZE_TYPE__)n);
  if (a == 0)
    abort();
  return a;
}

int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n <= 1 || n >= 100000)
    return 0;
  int *a = fill(n);
  int last = 0;
  for (int i = 0; i < n; i++) {
    a[i] = last;
    last = i;
    check(last < n);
  }
  return 0;
}
