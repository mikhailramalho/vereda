// RUN: --unwind 5
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: main\.assertion\.1
#include <getopt.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char p[] = "p", a[] = "-a";
  char *argv[] = {p, a, 0};
  getopt(2, argv, "+a");
  __VERIFIER_assert(optind == 1);
  return 0;
}
