// RUN: --unwind 1
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The permutation of argv is no loop of the program: --unwind does not count
// it. The strings keep their bytes and argv its ends.
#include <getopt.h>
extern void __VERIFIER_assert(int);
char p[] = "p", x[] = "x", a[] = "-a";
char *argv[] = {p, x, a, x, a, x, a, x, 0};
int main(void) {
  getopt(8, argv, "a");
  getopt(8, argv, "a");
  __VERIFIER_assert(argv[0] == p && !argv[8] && argv[5]);
  __VERIFIER_assert(x[0] == 'x' && a[1] == 'a');
}
