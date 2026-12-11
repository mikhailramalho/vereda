// RUN: --unwind 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <getopt.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char p[] = "p", a[] = "-a";
  char *argv[] = {p, a, 0};
  // These extern globals must acquire the model's initial definitions.
  __VERIFIER_assert(optind == 1 && opterr == 1 && optopt == '?' && !optarg);
  getopt(2, argv, "+a");
  __VERIFIER_assert(1 <= optind && optind <= 2);
  optind = 0;
  getopt(2, argv, "+a");
  __VERIFIER_assert(1 <= optind && optind <= 2);
  return 0;
}
