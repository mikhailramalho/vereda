// RUN: --unwind 12
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <getopt.h>
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);

int main(void) {
  char p[] = "p", t[] = "-t", f[] = "-f", a[] = "-a", b[] = "x";
  char output[] = "--output", quiet[] = "--quiet";
  char *options[] = {t, f, a, output, quiet};
  char *argv[] = {p, options[(unsigned)__VERIFIER_nondet_int() % 5], b, 0};
  struct option table[] = {{"output", required_argument, 0, 130},
                           {"quiet", no_argument, 0, 131},
                           {0, 0, 0, 0}};
  int c = getopt_long(3, argv, "at:f:", table, 0);
  if (c == 't' || c == 'f' || c == 130) {
    __VERIFIER_assert(optarg != 0);
    __VERIFIER_assert(*optarg >= 0);
  }
  if (c == 'a' || c == 131)
    __VERIFIER_assert(optarg == 0);
  return 0;
}
