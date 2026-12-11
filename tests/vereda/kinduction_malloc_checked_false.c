// RUN: -m32 --k-induction --max-k-step 16 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --k-induction --max-k-step 16 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// As kinduction_malloc_checked_safe.c, but the assertion fails in the sixth
// iteration when n is above five: the step that now runs must not hold.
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
    check(last != 5);
  }
  return 0;
}
