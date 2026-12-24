// RUN: --unwind 10
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: main\.assertion\.1
// An element the program left null is the argument of the option before it.
#include <getopt.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char p[] = "p", f[] = "-f";
  char *argv[] = {p, f, 0, 0};
  int c = getopt(3, argv, "+f:");
  __VERIFIER_assert(c != 'f' || optarg);
}
