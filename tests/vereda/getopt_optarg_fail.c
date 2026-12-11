// RUN: --unwind 12
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: main\.assertion\.1
// --req=x gives 'r' with optarg "x".
#include <getopt.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char p[] = "p", a[] = "--req=x";
  char *argv[] = {p, a, 0};
  struct option longopts[] = {{"req", required_argument, 0, 'r'}, {0, 0, 0, 0}};
  int c = getopt_long(2, argv, "", longopts, 0);
  __VERIFIER_assert(c != 'r' || optarg == 0);
  return 0;
}
