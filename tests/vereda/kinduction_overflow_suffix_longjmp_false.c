// RUN: -m32 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 3
// RUN: -m64 --property-file %S/properties/no-overflow.prp --k-induction --max-k-step 3
// EXPECT: ^FALSE_OVERFLOW$
// EXPECT-NOT: VERIFICATION SUCCESSFUL
// A nonlocal transfer can return to the checked branch.

extern unsigned __VERIFIER_nondet_uint(void);
static volatile unsigned saved;

__attribute__((noinline)) static unsigned bit(unsigned n) {
  return 1u << n;
}

#include <setjmp.h>
static jmp_buf buf;

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  if (n < 32)
    saved = bit(n);
  if (setjmp(buf))
    saved = bit(n);
  else if (n == 33)
    longjmp(buf, 1);
  for (unsigned i = 0; i < n; ++i)
    saved += i;
  return 0;
}
