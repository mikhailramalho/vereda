/* #10081: --force-malloc-success makes calloc succeed under --sv-comp too. */
#include <stdlib.h>
extern void reach_error(void);
int main()
{
  int *p = calloc(4, sizeof(int));
  if (p == 0)
    reach_error();
  return 0;
}
// Imported from ESBMC regression/esbmc/github_10081
// RUN: --force-malloc-success --ub-pointer-check=false --runtime-checks=false --sanitizer-checks=false --error-call=reach_error
// EXPECT: ^VERIFICATION SUCCESSFUL$
