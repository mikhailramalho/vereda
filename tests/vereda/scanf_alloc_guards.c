// RUN: -m32 --unwind 5
// RUN: -m64 --unwind 5
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(void) {
  char *a = NULL, *b = NULL;
  int r = scanf("%3ms%2m[abc]", &a, &b);
  if (r < 1) assert(a == NULL);
  if (r < 2) assert(b == NULL);
  if (r == 2) {
    assert(b && b != a && strlen(b) <= 2);
    free(b);
  }
  if (r >= 1) {
    assert(a && strlen(a) <= 3);
    free(a);
  }
  // A conversion skipped after an earlier failure cannot replace an
  // existing pointer.
  char sentinel, *p = &sentinel;
  int n;
  r = scanf("%d%ms", &n, &p);
  if (r < 1) assert(p == &sentinel);
  if (r == 2) free(p);
  return 0;
}
