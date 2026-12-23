// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The runtime's strings are already live when malloc chooses a fresh base.
// Read a selected slot before allocation and the first unmodelled slot
// afterwards. Neither may name the new object (#2393).
#include <stdlib.h>
extern void reach_error(void);
extern int __VERIFIER_nondet_int(void);
int main(int argc, char **argv) {
  int i = __VERIFIER_nondet_int();
  if (i < 9 || i >= argc)
    return 0;
  char *saved = argv[i];
  char *p = malloc(16);
  if (p) {
    if (argv[9] == p || saved == p)
      reach_error();
    free(p);
  }
  return 0;
}
