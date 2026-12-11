// RUN: --unwind 8
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: dereference failure: invalidated dynamic object
// getopt always reads optstring, so a freed one is a use after free.
#include <getopt.h>
#include <stdlib.h>
#include <string.h>
int main(void) {
  char p[] = "p", a[] = "-a";
  char *argv[] = {p, a, 0};
  char *optstring = malloc(3);
  if (!optstring)
    return 0;
  strcpy(optstring, "a");
  free(optstring);
  return getopt(2, argv, optstring);
}
