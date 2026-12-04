/* The addresses of two differently named objects, declared or allocated,
 * are never the same object, so each claim below folds in the simplifier
 * and none reaches the solver. */
int a, b;
int arr[4];
struct pair
{
  int x, y;
} s;

int main()
{
  long *p = __builtin_alloca(sizeof(long));
  long *q = __builtin_alloca(sizeof(long));
  __VERIFIER_assert(&a != &b); // two globals
  __VERIFIER_assert(&arr[1] != &b); // element and global
  __VERIFIER_assert(&s.y != &arr[2]); // member and element
  __VERIFIER_assert(p != q); // two allocations
  __VERIFIER_assert(&arr[0] < &arr[3]); // one array
  return 0;
}
// Imported from ESBMC regression/esbmc/same_object_distinct_fold
// Rewritten without __ESBMC_same_object and __ESBMC_POINTER_OBJECT: == and != tell objects apart,
// and a relational comparison, which must stay in one object, says two pointers share one.
// EXPECT: ^VERIFICATION SUCCESSFUL$
