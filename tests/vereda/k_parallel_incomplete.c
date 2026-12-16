// RUN: -m32 --k-induction --max-k-step 8
// RUN: -m32 --k-induction-parallel --max-k-step 8
// RUN: -m64 --k-induction --max-k-step 8
// RUN: -m64 --k-induction-parallel --max-k-step 8
// EXPECT: ^VERIFICATION (FAILED|UNKNOWN: incomplete: a string read)
// A defined counterexample can be found before the incomplete base by the
// inductive search. Otherwise the base stops at its unsupported string read;
// it must not deepen merely to reach the later assertion.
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
