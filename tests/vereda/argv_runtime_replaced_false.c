// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
// An explicit pointer store in the tail of argv may name a new block.
#include <stdlib.h>
extern void reach_error(void);
int main(int argc, char **argv) {
  if (argc <= 10)
    return 0;
  char *p = malloc(16);
  if (p) {
    argv[10] = p;
    if (argv[argc - 1] == p)
      reach_error();
    free(p);
  }
  return 0;
}
