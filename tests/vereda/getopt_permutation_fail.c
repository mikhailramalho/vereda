// RUN: --unwind 12
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: main\.assertion\.
// The operand moves behind both options.
#include <getopt.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char p[] = "p", x[] = "x", a[] = "-a", b[] = "-b";
  char *argv[] = {p, x, a, b, 0};
  while (getopt(4, argv, "ab") != -1) {}
  __VERIFIER_assert(!(argv[1] == a && argv[2] == b && argv[3] == x && optind == 3));
}
