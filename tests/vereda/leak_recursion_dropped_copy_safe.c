// RUN: -m32 --property-file %S/properties/valid-memsafety.prp
// RUN: -m64 --property-file %S/properties/valid-memsafety.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// t holds the block, but a pass drops the copy nothing reads and its record.
#include <stdlib.h>
struct S { char *x; long n; };
int cnt;
static void f(int n) {
  struct S s, t;
  s.n = 1;
  s.x = malloc(4);
  if (s.x)
    ++cnt;
  t = s;
  s.x = NULL;
  if (n == 0)
    exit(0);
  f(n - 1);
  ++cnt;
}
int main(void) { f(2); return 0; }
