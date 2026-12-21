// RUN:
// RUN: --no-incremental-bmc --unwind 1
// EXPECT: ^VERIFICATION FAILED$
// EXPECT-NOT: SUCCESS +\[main\.assertion\.1\]
// The first assertion holds in the chain order only: when the second one
// fails, the results must not list the first as passed.
#include <assert.h>
#include <stdint.h>
extern int __VERIFIER_nondet_int(void);
int a, b;
int main(void) {
  if (__VERIFIER_nondet_int())
    assert((uintptr_t)&a < (uintptr_t)&b);
  else
    assert(0);
  return 0;
}
