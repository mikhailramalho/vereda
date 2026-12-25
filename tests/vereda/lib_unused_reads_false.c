// RUN: --property valid-memsafety -D CASE=0
// RUN: --property valid-memsafety -D CASE=1
// RUN: --property valid-memsafety -D CASE=2
// RUN: --property valid-memsafety -D CASE=3
// RUN: --property valid-memsafety -D CASE=4
// RUN: --property valid-memsafety -D CASE=5
// RUN: --property valid-memsafety -D CASE=6
// RUN: --property valid-memsafety -D CASE=7
// RUN: --property valid-memsafety -D CASE=0 -D FREED
// RUN: --property valid-memsafety -D CASE=1 -D FREED
// RUN: --property valid-memsafety -D CASE=2 -D FREED
// RUN: --property valid-memsafety -D CASE=3 -D FREED
// RUN: --property valid-memsafety -D CASE=4 -D FREED
// RUN: --property valid-memsafety -D CASE=5 -D FREED
// RUN: --property valid-memsafety -D CASE=6 -D FREED
// RUN: --property valid-memsafety -D CASE=7 -D FREED
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: ^FALSE_DEREF$
// Nothing uses the result of these calls, but each reads through a pointer to
// an object whose life has ended.
#include <stdlib.h>
#include <string.h>
int main(void) {
  char *q;
  int r;
#ifdef FREED
  q = malloc(4);
  if (!q)
    return 0;
  memcpy(q, "\1\2\3", 4);
  free(q);
#else
  { char a[4] = {1, 2, 3, 0}; q = a; }
#endif
  switch (CASE) {
  case 0: r = memchr(q, 2, 4) != 0; break;
  case 1: r = strlen(q); break;
  case 2: r = strchr(q, 2) != 0; break;
  case 3: r = strcmp(q, "ab"); break;
  case 4: r = strncmp(q, "abc", 3); break;
  case 5: r = memcmp(q, "abcd", 4); break;
  case 6: r = memcmp(q, "a", 1); break;
  case 7: r = strcmp(q, ""); break;
  }
}
