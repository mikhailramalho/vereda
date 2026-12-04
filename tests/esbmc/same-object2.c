#include <assert.h>
#include <stdlib.h>

/* Pointers chosen by nondet values: one array is one object whatever the
 * indices, and members of one struct are one object. */
struct Point {
    int x, y;
};

int main()
{
  int sx, sy;
  int *sp = __VERIFIER_nondet_bool() ? &sx : &sy;
  int *sq = __VERIFIER_nondet_bool() ? &sx : &sy;
  assert(sp == sp && sq == sq);

  int arr[4];
  int idx1 = __VERIFIER_nondet_int(), idx2 = __VERIFIER_nondet_int();
  __VERIFIER_assume(idx1 >= 0 && idx1 < 4);
  __VERIFIER_assume(idx2 >= 0 && idx2 < 4);

  // Same array, symbolic indices: one object
  assert(&arr[idx1] <= &arr[idx2] || &arr[idx1] > &arr[idx2]);

  // Different arrays: never equal
  int other[4];
  assert(&arr[idx1] != &other[idx2]);

  struct Point spoint1, spoint2;
  int *field1 = __VERIFIER_nondet_bool() ? &spoint1.x : &spoint1.y;

  // Same struct, either field: one object
  assert(&spoint1.x <= field1);

  // Different structs
  assert(&spoint1.x != &spoint2.x);

  return 0;
}
// Imported from ESBMC regression/esbmc/same-object2
// Rewritten without __ESBMC_same_object and __ESBMC_POINTER_OBJECT: == and != tell objects apart,
// and a relational comparison, which must stay in one object, says two pointers share one.
// EXPECT: ^VERIFICATION SUCCESSFUL$
