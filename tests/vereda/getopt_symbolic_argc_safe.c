// RUN: --unwind 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
// With an argc the walk does not know, argv[0] and the range of optind hold.
#include <getopt.h>
extern void __VERIFIER_assert(int);
extern int __VERIFIER_nondet_int(void);
extern void __VERIFIER_assume(int);
int main(void) {
  char p[] = "p", x[] = "x", a[] = "-a";
  char *argv[] = {p, x, a, 0};
  int argc = __VERIFIER_nondet_int();
  __VERIFIER_assume(1 <= argc && argc <= 3);
  getopt(argc, argv, "a");
  getopt(argc, argv, "a");
  __VERIFIER_assert(argv[0] == p && 1 <= optind && optind <= argc);
}
