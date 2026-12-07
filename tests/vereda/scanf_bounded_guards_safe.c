// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <assert.h>
#include <stdio.h>
int main(void) {
  char a[4] = "ABC", b[4] = "DEF", c[4] = "GHI";
  int r = scanf("%3s%3[abc]%3c", a, b, c);
  if (r < 1) assert(a[0] == 'A' && a[1] == 'B' && a[2] == 'C' && a[3] == 0);
  if (r < 2) assert(b[0] == 'D' && b[1] == 'E' && b[2] == 'F' && b[3] == 0);
  assert(c[3] == 0);
  if (r < 3) assert(c[0] == 'G' && c[1] == 'H' && c[2] == 'I');
  return 0;
}
