// RUN: --unwind 12
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The first occurrence of a character gives its rule; ':' and ';' are never
// options; bytes above 127 come back as negative chars.
#include <getopt.h>
extern void __VERIFIER_assert(int);
int main(void) {
  char p[] = "p", x[] = "-x", y[] = "y";
  char *argv[] = {p, x, y, 0};
  int c = getopt(3, argv, "+:b:ab;\xe9:");
  __VERIFIER_assert(c != 'b' || optarg);
  __VERIFIER_assert(c != 'a' || !optarg);
  __VERIFIER_assert(c != (char)0xe9 || optarg);
  __VERIFIER_assert(c != ';' && c != '+' && c != 'c');
}
