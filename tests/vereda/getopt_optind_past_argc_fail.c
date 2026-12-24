// RUN: --unwind 10
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: main\.assertion\.1
// glibc parses argv[optind] even when the program put optind past argc.
#include <getopt.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char p[] = "p", a[] = "-a";
  char *argv[] = {p, a, a, a, a, 0};
  optind = 3;
  getopt(2, argv, "+a");
  __VERIFIER_assert(optind <= 3);
}
