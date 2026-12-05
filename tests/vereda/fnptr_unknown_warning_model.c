// A call through an unknown pointer inside a library model is named at the
// program's call to the model, once for each such call (#825).
// RUN: --unwind 3
// EXPECT: ^\[WARNING\] call through a pointer to no function of the program at file \S*fnptr_unknown_warning_model\.c line 13 column 3 function main$
// EXPECT: ^\[WARNING\] call through a pointer to no function of the program at file \S*fnptr_unknown_warning_model\.c line 14 column 3 function main$
// EXPECT-NOT: ^\[WARNING\] call through .*function qsort$
#include <stdlib.h>
extern int (*cmp)(const void *, const void *);
int a[2], b[2];
int main(void) {
  a[0] = 2;
  b[0] = 3;
  qsort(a, 2, sizeof *a, cmp);
  qsort(b, 2, sizeof *b, cmp);
  return 0;
}
