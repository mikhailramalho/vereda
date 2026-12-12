// RUN: --property-file %S/properties/no-overflow.prp --unwind 12
// EXPECT: ^VERIFICATION SUCCESSFUL$
// A comm-like program name survives getopt's argv exchange, which havocs
// the argument bytes. Checking printf's strings must cost nothing when
// only arithmetic overflow is requested.
#include <getopt.h>
#include <stdio.h>
#include <string.h>

extern char __VERIFIER_nondet_char(void);

int main(void) {
  char arguments[4][11];
  char *argv[5];
  for (int i = 0; i < 4; ++i) {
    argv[i] = arguments[i];
    for (int j = 0; j < 10; ++j)
      arguments[i][j] = __VERIFIER_nondet_char();
    arguments[i][10] = 0;
  }
  argv[4] = 0;
  char *slash = strrchr(argv[0], '/');
  char *name = slash ? slash + 1 : argv[0];
  for (int i = 0; i < 3; ++i) {
    getopt(4, argv, "123z");
    printf("Usage: %s\n", name);
  }
  return 0;
}
