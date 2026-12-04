#include <assert.h>
#include <stdlib.h>

/* Two pointers into one object compare with <= without a same-object
 * violation; pointers to distinct objects compare unequal. */
struct Point {
    int x, y;
};

struct Container {
    int data[3];
    int value;
};

void test_function_params(int *a, int *b, int *c)
{
  // a and c point to same object, b points to different object
  assert(a == c);
  assert(a != b);
  assert(b != c);
}

int main()
{
  int *p, *q, *r;
  int x = 10, y = 11;
  p = &x;
  q = &y;
  r = &x;

  // Same pointer, same object
  assert(p <= p);
  assert(p <= r && r <= p);

  // Different objects
  assert(p != q);
  assert(q != r);
  assert(&x != &y);

  int *s = NULL;
  assert(s == NULL);

  int arr[5] = {1, 2, 3, 4, 5};
  int other[3] = {6, 7, 8};

  // Elements of one array: one object
  assert(&arr[0] <= &arr[0]);
  assert(&arr[0] < &arr[1]);
  assert(&arr[1] < &arr[3]);

  // Elements of different arrays: different objects
  assert(&arr[0] != &other[0]);
  assert(&arr[2] != &other[1]);

  struct Point p1 = {1, 2};
  struct Point p2 = {3, 4};

  // Members of one struct: one object
  assert(&p1.x < &p1.y);
  assert(&p1.y > &p1.x);

  // Members of different structs: different objects
  assert(&p1.x != &p2.x);
  assert(&p1.y != &p2.y);
  assert(&p1.x != &p2.y);

  x = 42;
  int *ip = &x;
  void *vp = &x;

  // One object through different pointer types
  assert(ip == (int *)vp);
  assert(vp == (void *)ip);

  p = NULL;
  q = NULL;
  x = 10;
  r = &x;

  // Both null; one null, one not
  assert(p == q);
  assert(p != r);
  assert(r != NULL);

  struct Container c1 = {{1, 2, 3}, 42};
  struct Container c2 = {{4, 5, 6}, 84};

  // Parts of one container: one object
  assert(&c1.data[0] < &c1.data[1]);
  assert((char *)&c1.data[0] < (char *)&c1.value);

  // Parts of different containers: different objects
  assert(&c1.data[0] != &c2.data[0]);
  assert(&c1.value != &c2.value);

  x = 1;
  y = 2;
  test_function_params(&x, &y, &x);

  return 0;
}
// Imported from ESBMC regression/esbmc/same-object1
// Rewritten without __ESBMC_same_object and __ESBMC_POINTER_OBJECT: == and != tell objects apart,
// and a relational comparison, which must stay in one object, says two pointers share one.
// EXPECT: ^VERIFICATION SUCCESSFUL$
