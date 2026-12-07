// RUN: -m64 --unwind 6 --no-unwinding-assertions
// RUN: -m32 --unwind 6 --no-unwinding-assertions
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Reads of an argument up to its NUL stay in its object, and so do strlen
// and strcpy into a buffer of its length (#863).
#include <stdlib.h>
#include <string.h>
extern void __VERIFIER_assert(int);
int main(int argc, char **argv) {
  if (argc < 2)
    return 0;
  int n = 0;
  for (const char *p = argv[1]; *p; ++p)
    ++n;
  size_t len = strlen(argv[1]);
  __VERIFIER_assert(len == (size_t)n);
  char *copy = malloc(len + 1);
  if (!copy)
    return 0;
  strcpy(copy, argv[1]);
  __VERIFIER_assert(copy[len] == 0);
  int r = argv[1][len] + copy[0];
  free(copy);
  return r;
}
