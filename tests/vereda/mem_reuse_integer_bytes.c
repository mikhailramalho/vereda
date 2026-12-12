// RUN: -m32 --dump-ir-only
// RUN: -m64 --dump-ir-only
// EXPECT-NOT: vereda.address-compares
// Integer fields beside a pointer do not observe pointer bytes (#1677).
#include <string.h>
#include <stdlib.h>
struct fields { int *p; unsigned value; } a, b;
int compare_fields(const void *x, const void *y) {
  return memcmp(x, y, sizeof a.value);
}
int main(void) {
  a.p = malloc(4);
  a.value = 7;
  memcpy(&b, &a, sizeof a);
  b.value = 8;
  int result = compare_fields(&a.value, &b.value);
  free(a.p);
  return result == 0;
}
