// From #1264
// RUN: --unwind 2
// RUN: --unwind 2 --runtime-checks=false --sanitizer-checks=false --memory-event-checks --memory-leak-check --no-reachable-memory-leak --no-abnormal-memory-leak --prune-const-writes
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: invalidated dynamic object
// EXPECT-NOT: VERIFICATION SUCCESSFUL
extern void *malloc(unsigned long);
extern void free(void *);
extern void __VERIFIER_assume(int);
int main(void) {
  int *a = malloc(4 * sizeof *a);
  __VERIFIER_assume(a != 0);
  a[0] = 5;
  a[1] = 0;
  a[2] = 7;
  a[3] = 0;
  free(a);
  int i = 0;
  while (a[i] != 0)
    ++i;
}
