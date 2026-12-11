// RUN: --unwind 2
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[\w+\.null-pointer-dereference\.1\]
// An offset into an allocation that may have failed is no array: on that
// side the exec call reads its argv through a null pointer (#1467).
#include <stdlib.h>
#include <unistd.h>

int main(void) {
  char **argv = malloc(2 * sizeof *argv);
  if (argv) {
    argv[0] = "x";
    argv[1] = 0;
  }
  execv("/nonexistent-vereda", argv + 1);
  return 0;
}
