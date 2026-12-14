// RUN: -m32 --k-induction --max-k-step 8
// RUN: -m32 --k-induction-parallel --max-k-step 8
// RUN: -m64 --k-induction --max-k-step 8
// RUN: -m64 --k-induction-parallel --max-k-step 8
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
extern int __VERIFIER_nondet_int(void);
extern unsigned long __VERIFIER_nondet_ulong(void);
int main(void) {
  unsigned i = 0;
  while (__VERIFIER_nondet_int()) {
    if (i == 2) {
      unsigned long n = __VERIFIER_nondet_ulong();
      char *s = n ? malloc(n) : 0;
      if (s) {
        s[n - 1] = 0;
        puts(s);
        free(s);
      }
    }
    assert(i != 5);
    i++;
  }
  return 0;
}
