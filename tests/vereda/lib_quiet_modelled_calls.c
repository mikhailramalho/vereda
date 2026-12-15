// The walker models both literal formats and formats resolved from a local
// buffer, so these library calls do not warn about a missing body.
// EXPECT-NOT: no body for function (srand|printf|fprintf|.*scanf)$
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
