// RUN: --unwind 12
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <getopt.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char p[] = "p", a[] = "operand", b[] = "-b";
  char *args[] = {p, a, b, a, 0};
  getopt(4, args, "b");
  getopt(4, args, "b");
  __VERIFIER_assert(args[0] == p && args[4] == 0);
  __VERIFIER_assert(a[0] == 'o' && b[1] == 'b');
  __VERIFIER_assert((args[1] == a) + (args[2] == a) + (args[3] == a) == 2);
  __VERIFIER_assert((args[1] == b) + (args[2] == b) + (args[3] == b) == 1);
}
