// RUN: -m32 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --force-malloc-success=false
// RUN: -m64 --k-induction --max-k-step 4 --property-file %S/properties/unreach-call.prp --force-malloc-success=false
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The allocation may fail. Only reachability of the error call is
// checked here, independently of the validity of the writes.
extern int __VERIFIER_nondet_int(void);
extern void reach_error(void);
static void check(int cond) {
  if (!cond)
    reach_error();
}
extern void *malloc(__SIZE_TYPE__);

int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n <= 1 || n >= 100000)
    return 0;
  int *a = malloc(sizeof(int) * (__SIZE_TYPE__)n);
  int last = 0;
  for (int i = 0; i < n; i++) {
    a[i] = last;
    last = i;
    check(last < n);
  }
  return 0;
}
