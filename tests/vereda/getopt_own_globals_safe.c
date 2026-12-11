// RUN: --unwind 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <getopt.h>
extern void __VERIFIER_assert(int);
int optind = 2, opterr = 0, optopt = 42;
char *optarg;
int main(void) {
  char p[] = "p", ignored[] = "x", a[] = "-a";
  char *argv[] = {p, ignored, a, 0};
  __VERIFIER_assert(optind == 2 && opterr == 0 && optopt == 42);
  getopt(3, argv, "+a");
  __VERIFIER_assert(1 <= optind && optind <= 3 && opterr == 0);
  return 0;
}
