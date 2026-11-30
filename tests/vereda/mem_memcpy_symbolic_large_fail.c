// The known byte at 4000 is overwritten once the size passes it. A size
// past the object would be caught by the bounds check of issue #463;
// n is constrained here so the lambda-model check fires instead.
// EXPECT: ^  FAILED       \[main\.assertion\.1\]  line 17  __VERIFIER_assert$
// EXPECT: ^VERIFICATION FAILED$
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);
char big[4096], other[4096];

int main(void) {
  unsigned n = __VERIFIER_nondet_uint();
  __VERIFIER_assume(n <= 4096);
  big[4000] = 9;
  other[4000] = 4;
  memcpy(big, other, n);
  __VERIFIER_assert(big[4000] == 9);
  return 0;
}
