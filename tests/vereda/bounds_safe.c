// Accesses that stay within their objects pass: every element of a local,
// a global and a heap array, the bytes of a struct through a char pointer,
// a pointer one past the end that is computed but not dereferenced, an
// extern array of unknown size, and a pointer a bodyless function returns.
// RUN: -m64 --multi-property
// RUN: -m32 --multi-property
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT-NOT: FAILED
#include <stdlib.h>

extern unsigned __VERIFIER_nondet_uint(void);
extern char buf[];
extern char *outside(void);
struct s { int a; short b; char c; } g = {1, 2, 3};
int arr[8];

int main(void) {
  int a[8] = {0};
  unsigned i = __VERIFIER_nondet_uint();
  if (i >= 8)
    return 0;
  a[i] = 1;
  arr[i] = a[i];
  int *h = malloc(8 * sizeof(int));
  if (!h)
    return 0;
  h[i] = arr[i];
  int *end = a + 8;
  unsigned char *bytes = (unsigned char *)&g;
  unsigned sum = 0;
  for (unsigned k = 0; k < sizeof g; ++k)
    sum += bytes[k];
  char *o = outside();
  if (o)
    sum += o[0];
  sum += buf[i];
  free(h);
  return (int)sum + (end - a);
}
