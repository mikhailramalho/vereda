// RUN: -m32
// RUN: -m64
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Only the pointer is accessed in the middle array. The tag must still
// cross both copies, even when only the outer arrays split it out.
#include <string.h>
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);
extern void __VERIFIER_assert(int);

struct entry { int *p; unsigned tag; };
static struct entry source[16], middle[16], result[16];
static int value = 27;

int main(void) {
  unsigned i = __VERIFIER_nondet_uint();
  __VERIFIER_assume(i < 16);
  source[i].p = &value;
  source[i].tag = i + 1;
  memcpy(middle, source, sizeof middle);
  __VERIFIER_assert(middle[i].p == &value);
  source[i].tag = 0;
  memcpy(result, middle, sizeof result);
  middle[i].p = 0;
  __VERIFIER_assert(*result[i].p == 27);
#ifdef BAD
  __VERIFIER_assert(result[i].tag == 0);
#else
  __VERIFIER_assert(result[i].tag == i + 1);
#endif
}
