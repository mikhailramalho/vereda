// srand has a model that does nothing, and printf and scanf with a constant
// format are modelled by the walker, so none of them warns of a missing
// body; a format the walker cannot read still does.
// EXPECT-NOT: no body for function (srand|printf|.*scanf)$
// EXPECT: ^\[WARNING\] no body for function fprintf$
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <stdio.h>
#include <stdlib.h>
int main(void) {
  int x;
  srand(1);
  if (scanf("%d", &x) == 1)
    printf("%d\n", x);
  char format[] = "%d\n";
  fprintf(stderr, format, 1);
  return 0;
}
