/* offsetof expands to a builtin, which must not be left as a bodyless call;
   two distinct objects compare unequal. */
#include <assert.h>
#include <stddef.h>

struct s
{
  int x;
  int y;
};

int a, b;

int main(void)
{
  assert(offsetof(struct s, y) == sizeof(int));
  assert(&a == &a);
  assert(&a != &b);
  return 0;
}
// Imported from ESBMC regression/esbmc/irep2_only_pointer_intrinsics
// Rewritten without __ESBMC_same_object and __ESBMC_POINTER_OBJECT: == and != tell objects apart,
// and a relational comparison, which must stay in one object, says two pointers share one.
// EXPECT: ^VERIFICATION SUCCESSFUL$
