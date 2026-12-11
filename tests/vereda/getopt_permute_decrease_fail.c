// RUN: --unwind 8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: main\.assertion\.1
// Final -1 in GNU PERMUTE mode restores the first non-option index.
#include <getopt.h>
#include <stdlib.h>
extern void __VERIFIER_assert(int);
int main(void) {
  if (getenv("POSIXLY_CORRECT"))
    return 0;
  char p[] = "p", a[] = "operand", b[] = "-a";
  char *argv[] = {p, a, b, 0};
  getopt(3, argv, "a");
  int before = optind;
  int c = getopt(3, argv, "a");
  __VERIFIER_assert(c != -1 || optind >= before);
  return 0;
}
