// RUN: -m32 --unwind 2
// RUN: -m64 --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[\w+\.(heap-)?array-bounds-violated
// Only the longer allocation has space for the null entry.
#include <stdlib.h>
#include <unistd.h>
extern unsigned __VERIFIER_nondet_uint(void);

int main(void) {
  unsigned n = 2 + (__VERIFIER_nondet_uint() & 1);
  char **args = malloc(n * sizeof *args);
  if (!args)
    return 0;
  args[1] = "x";
  if (n == 3)
    args[2] = 0;
  execv("/nonexistent-vereda", args + 1);
  free(args);
  return 0;
}
