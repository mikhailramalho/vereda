// RUN: -m32 --max-k-step 9 -DRELEASE --termination --prune-const-writes
// RUN: -m64 --max-k-step 9 -DRELEASE --termination --prune-const-writes
// RUN: -m32 --max-k-step 9 -DESCAPE --termination --prune-const-writes
// RUN: -m64 --max-k-step 9 -DESCAPE --termination --prune-const-writes
// RUN: -m32 --max-k-step 9 -DUNWRITTEN --termination --prune-const-writes
// RUN: -m64 --max-k-step 9 -DUNWRITTEN --termination --prune-const-writes
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// EXPECT-NOT: FAILED CHECK: non-termination
extern int __VERIFIER_nondet_int(void);
#include <stdlib.h>
int *escaped;
int main(void) {
  int n = __VERIFIER_nondet_int();
  if (n <= 0 || n > 6)
    return 0;
  int *a = malloc(n * sizeof *a);
  if (!a)
    return 0;
#ifndef UNWRITTEN
  a[n - 1] = 1;
#endif
#ifdef RELEASE
  free(a);
#elif defined(ESCAPE)
  escaped = a;
#endif
  while (a[n - 1])
    a[n - 1] = 1;
  return 0;
}
