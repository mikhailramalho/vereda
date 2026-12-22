// RUN: -m32 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 --max-k-step 9 --termination --prune-const-writes
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: FAILED CHECK: non-termination
extern int __VERIFIER_nondet_int(void);
struct item { unsigned char active; int next; };
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n < 2 || n > 5)
    return 0;
  struct item a[n];
  for (int i = 0; i < n; ++i) {
    a[i].next = (i + 1) % n;
    a[i].active = 1;
  }
  int i = 0;
  while (a[i].active) {
    a[i].active = 0;
    i = a[i].next;
  }
  return 0;
}
