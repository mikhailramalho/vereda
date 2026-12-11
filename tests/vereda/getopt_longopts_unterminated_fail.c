// RUN: --unwind 8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: array bounds violated
// MODE: KNOWNBUG
// The getopt model reads one longopts entry, not the scan up to it (#1514).
// longopts without the null-name entry: the scan for --y reads past it.
#include <getopt.h>
int main(void) {
  char p[] = "p", y[] = "--y";
  char *argv[] = {p, y, 0};
  struct option longopts[] = {{"x", no_argument, 0, 'x'}};
  return getopt_long(2, argv, "", longopts, 0);
}
