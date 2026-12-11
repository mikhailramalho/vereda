// RUN: --unwind 2 -DCASE=1
// RUN: --unwind 2 -DCASE=2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: \[main\.invalidated-dynamic-object\.1\]
// A bodyless call, or one whose model ignores its string, reads the
// string's first byte, here in a freed object (#1504).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>

int main(void) {
  char *p = malloc(4);
  if (!p)
    return 0;
  strcpy(p, "abc");
  free(p);
#if CASE == 1
  return fopen(p, "r") != 0;
#else
  return opendir(p) != 0;
#endif
}
