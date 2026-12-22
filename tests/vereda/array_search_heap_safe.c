// From #1264
// RUN: --unwind 2
// RUN: --unwind 2 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: VERIFICATION FAILED
extern int __VERIFIER_nondet_int(void);
extern void *malloc(unsigned long);
extern void free(void *);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
static int find(int *a) {
  int i = 0;
  while (a[i] != 0)
    ++i;
  return i;
}
int main(void) {
  int *a = malloc(4 * sizeof *a);
  __VERIFIER_assume(a != 0);
  a[0] = __VERIFIER_nondet_int() | 1;
  a[1] = 0;
  a[2] = 7;
  a[3] = 0;
  int i = find(a);
  free(a);
  __VERIFIER_assert(i == 1);
}
