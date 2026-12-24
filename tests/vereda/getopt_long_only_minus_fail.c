// RUN: --unwind 12
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: main\.assertion\.1
// getopt_long_only takes a val of -1 for "not a long option": it goes on to
// the next element's "-a" and returns 'a' with the optarg of "-minus=3".
#include <getopt.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char p[] = "p", m[] = "-minus=3", a[] = "-a";
  char *argv[] = {p, m, a, 0};
  struct option longopts[] = {{"minus", required_argument, 0, -1}, {0, 0, 0, 0}};
  int c = getopt_long_only(3, argv, "+a", longopts, 0);
  __VERIFIER_assert(c != 'a' || !optarg);
}
