// RUN: --unwind 12
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: main\.assertion\.1
// The optstring is "a" or "a:", so 'a' may come without an argument.
#include <getopt.h>
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
int main(void) {
  char p[] = "p", a[] = "-a", y[] = "y", options[] = "a:";
  char *argv[] = {p, a, y, 0};
  if (__VERIFIER_nondet_int())
    options[1] = 0;
  int c = getopt(3, argv, options);
  __VERIFIER_assert(c != 'a' || optarg);
}
