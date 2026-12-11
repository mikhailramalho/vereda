// RUN: --unwind 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
#define _POSIX_C_SOURCE 200809L
#include <unistd.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char p[] = "p", a[] = "operand", b[] = "-a";
  char *argv[] = {p, a, b, 0};
  getopt(3, argv, "a");
  __VERIFIER_assert(argv[0] == p && argv[1] == a && argv[2] == b && !argv[3]);
  __VERIFIER_assert(optind >= 1 && optind <= 3);
  return 0;
}
