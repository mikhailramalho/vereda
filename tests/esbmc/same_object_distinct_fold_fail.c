/* A pointer that may hold either address is not folded: the solver still
 * finds the path where it points at a. */
int a, b;

int main()
{
  int *p = __VERIFIER_nondet_bool() ? &a : &b;
  __VERIFIER_assert(p != &a); // p may point at a
  return 0;
}
// Imported from ESBMC regression/esbmc/same_object_distinct_fold_fail
// Rewritten without __ESBMC_same_object and __ESBMC_POINTER_OBJECT: == and != tell objects apart,
// and a relational comparison, which must stay in one object, says two pointers share one.
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: \[main\.assertion\.1\]  line 8  __VERIFIER_assert
