// RUN: -m32 --k-induction --max-k-step 5
// RUN: -m64 --k-induction --max-k-step 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: Proved by k-induction
// EXPECT-NOT: VERIFICATION FAILED
// Issue #1802: the scanned integer must follow the bytes snprintf wrote.
#include <stdio.h>
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
static char buf[16];
static int m;
int main(void) {
  int n = 0;
  while (__VERIFIER_nondet_int()) {
    if (n < 5) ++n;
    snprintf(buf, sizeof buf, "%d", n);
    sscanf(buf, "%d", &m);
    __VERIFIER_assert(m <= 5);
  }
}
