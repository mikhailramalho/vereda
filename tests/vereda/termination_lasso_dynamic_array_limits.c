// RUN: -m32 -DESCAPE -DLENGTH=4 --max-k-step 9 --termination --prune-const-writes
// RUN: -m64 -DESCAPE -DLENGTH=4 --max-k-step 9 --termination --prune-const-writes
// RUN: -m32 -DLENGTH=9 --max-k-step 10 --termination --prune-const-writes
// RUN: -m64 -DLENGTH=9 --max-k-step 10 --termination --prune-const-writes
// RUN: -m32 -DLENGTH=5 --max-k-step 3 --termination --prune-const-writes
// RUN: -m64 -DLENGTH=5 --max-k-step 3 --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: FAILED CHECK: non-termination
#ifdef ESCAPE
int *escaped;
#endif
extern int __VERIFIER_nondet_int(void);
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n != LENGTH)
    return 0;
  int *a = __builtin_alloca(n * sizeof(int));
#ifdef ESCAPE
  escaped = a;
#endif
  for (int i = 0; i < n; ++i)
    a[i] = i + 1 == n ? 0 : i + 1;
  int i = 0;
  while (i >= 0 && i < n)
    i = a[i];
  return 0;
}
