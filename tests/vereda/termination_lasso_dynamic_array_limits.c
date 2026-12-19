// RUN: -m32 -DESCAPE -DLENGTH=4 --property termination --max-k-step 9
// RUN: -m64 -DESCAPE -DLENGTH=4 --property termination --max-k-step 9
// RUN: -m32 -DLENGTH=9 --property termination --max-k-step 10
// RUN: -m64 -DLENGTH=9 --property termination --max-k-step 10
// RUN: -m32 -DLENGTH=5 --property termination --max-k-step 3
// RUN: -m64 -DLENGTH=5 --property termination --max-k-step 3
// EXPECT: ^UNKNOWN$
// EXPECT-NOT: FALSE_TERMINATION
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
