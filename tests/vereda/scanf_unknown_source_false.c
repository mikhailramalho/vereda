// RUN: -m32 --property-file %S/properties/unreach-call.prp
// RUN: -m64 --property-file %S/properties/unreach-call.prp
// EXPECT: ^VERIFICATION FAILED$
#include <stdio.h>
extern void reach_error(void);
#define assert(p) ((p) ? (void)0 : reach_error())
int main(int argc, char **argv) {
  int value = 0;
  if (argc > 1 && sscanf(argv[1], "%d", &value) == 1)
    assert(value == 0);
}
