// RUN: -m32 --incremental-bmc --k-induction --max-k-step 5
// RUN: -m64 --incremental-bmc --k-induction --max-k-step 5
// EXPECT: Inductive step k = 1 inconclusive
// EXPECT: FAILED +\[main\.null-pointer-dereference\.1\].*null pointer passed as argument
// EXPECT: ^VERIFICATION FAILED$
// The first three increments pass a valid format. The arbitrary iteration
// can take the null branch before the base case reaches it.
#include <stdio.h>

extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  for (unsigned i = 0; i < 100; i += __VERIFIER_nondet_uint() & 1) {
    if (i == 3)
      printf(NULL, i);
    else
      printf("%u\n", i);
  }
}
