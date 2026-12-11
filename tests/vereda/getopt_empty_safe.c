// RUN: --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// glibc returns -1 for argc < 1 before reading anything or moving optind.
#include <getopt.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char *argv[] = {0};
  __VERIFIER_assert(getopt_long(0, argv, "a", 0, 0) == -1);
  __VERIFIER_assert(optind == 1 && !optarg && opterr == 1);
  return 0;
}
