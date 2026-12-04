#include <stdint.h>
#include <string.h>

/* A pointer made from a nondet integer can name any object whose address
 * the program exposed, a included (ESBMC #9272, #10798). */
uintptr_t __VERIFIER_nondet_uintptr(void);
uintptr_t exposed;
struct S
{
  int *p;
};
int main(void)
{
  int a = 1;
  exposed = (uintptr_t)&a;
  uintptr_t i = __VERIFIER_nondet_uintptr();
  struct S s;
  memcpy(&s, &i, sizeof s);
  __VERIFIER_assert(s.p != &a); // s.p may name a
  return 0;
}
// Imported from ESBMC regression/esbmc/github_10798_struct_fail
// Rewritten without __ESBMC_same_object and __ESBMC_POINTER_OBJECT: == and != tell objects apart,
// and a relational comparison, which must stay in one object, says two pointers share one.
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: \[main\.assertion\.1\]  line 19  __VERIFIER_assert
