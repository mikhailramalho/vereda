// A store executed repeatedly by the inner loop needs last-write composition.
// It must not be captured as one store guarded only by the last iteration.
// RUN: -m32 --unwind 4
// RUN: -m64 --unwind 4
// EXPECT: Summarised 1 array loop
// EXPECT-NOT: unwinding assertion loop
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stddef.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);
static unsigned out[16];
int main(void) {
  size_t n = __VERIFIER_nondet_uint(), m = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n >= 8 && n <= 16 && m >= 1 && m <= 3);
  for (size_t i = 0; i < n; ++i)
    for (size_t k = 0; k < 3 && k < m; ++k)
      out[i] = (unsigned)(k + 1);
  __VERIFIER_assert(out[0] == m);
}
