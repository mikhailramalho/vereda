// RUN: --unwind 12
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: main\.assertion\.1
#include <getopt.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char p[] = "p", a[] = "-o", b[] = "--output=";
  char *args[] = {p, a, b, 0};
  struct option table[] = {{"output", optional_argument, 0, 'o'}, {0, 0, 0, 0}};
  int first = getopt_long(3, args, "+o::", table, 0);
  int missing = first == 'o' && optarg == 0;
  int second = getopt_long(3, args, "+o::", table, 0);
  __VERIFIER_assert(!missing || second != 'o' || !optarg);
}
