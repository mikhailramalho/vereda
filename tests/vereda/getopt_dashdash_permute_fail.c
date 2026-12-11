// RUN: --unwind 10
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: main\.assertion\.1
// Even with "+", a second "--" after the program moved optind past the
// first one's operand swaps that operand behind it.
#include <getopt.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char p[] = "p", d1[] = "--", x[] = "x", d2[] = "--", y[] = "y";
  char *argv[] = {p, d1, x, d2, y, 0};
  getopt(5, argv, "+a");
  optind = 3;
  getopt(5, argv, "+a");
  __VERIFIER_assert(argv[2] == x && argv[3] == d2);
  return 0;
}
